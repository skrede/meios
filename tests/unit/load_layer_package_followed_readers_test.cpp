#include "xacro_include_tree.h"
#include "load_beside_root_fixture.h"

#include <meios/urdf.h>

#include <meios/io/source_stack.h>
#include <meios/io/directory_source.h>

#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/diagnostic_code.h>
#include <meios/diagnostic/capturing_log_sink.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstdint>
#include <filesystem>
#include <string_view>
#include <system_error>

using beside_root_fixture::load_outcome;

namespace
{

load_outcome load_with(const std::filesystem::path &document, const std::filesystem::path &layer, const meios::include_options &includes)
{
    meios::log_sink silent;
    meios::capturing_log_sink log{silent};
    meios::source_stack sources{meios::directory_source{layer, log}};
    meios::load_options options;
    options.includes = includes;
    return meios::load(document, options, sources, log);
}

meios::include_options following(bool follow)
{
    meios::include_options includes;
    includes.follow_outside_links = follow;
    return includes;
}

const load_outcome &shown(const load_outcome &loaded)
{
    if(!loaded)
        UNSCOPED_INFO(static_cast<std::int32_t>(loaded.error().code) << ": " << loaded.error().message);
    return loaded;
}

bool refuses(const load_outcome &loaded, meios::diagnostic_code code)
{
    return !shown(loaded) && loaded.error().code == code;
}

std::filesystem::path workspace(const include_tree::tree &held)
{
    held.write("ws/p/urdf/c.xacro", include_tree::binds("p_urdf_c"));
    return held.root() / "ws";
}

bool links_elsewhere(const include_tree::tree &held, const std::filesystem::path &ws, const std::string &leaf, std::string_view text)
{
    const std::filesystem::path target = held.write("elsewhere/z" + std::filesystem::path(leaf).extension().string(), text);
    return include_tree::linked(target, ws / leaf) && include_tree::linked(target, ws / "p" / leaf);
}

// The root names `<t>/b/ws` where the platform resolves it, while its lexical form names `<t>/a/ws`.
std::filesystem::path through_parent_step(const include_tree::tree &held)
{
    held.write("b/ws/p/urdf/c.xacro", include_tree::binds("p_urdf_c"));
    held.write("a/ws/secret.stl", "solid s\nendsolid s\n");
    held.write("a/ws/secret.yaml", "name: secret\n");
    const std::filesystem::path mesh = held.write("elsewhere/z.stl", "solid z\nendsolid z\n");
    const std::filesystem::path yaml = held.write("elsewhere/z.yaml", "name: elsewhere\n");
    const std::filesystem::path ws   = held.root() / "b" / "ws";
    std::error_code error;
    std::filesystem::create_directories(held.root() / "b" / "c", error);
    std::filesystem::create_directory_symlink(held.root() / "b" / "c", held.root() / "a" / "link", error);
    if(error || !include_tree::linked(mesh, ws / "linked.stl") || !include_tree::linked(yaml, ws / "linked.yaml"))
        return {};
    return held.root() / "a" / "link" / ".." / "ws";
}

bool refused_either_way(const std::filesystem::path &document, const std::filesystem::path &root, meios::diagnostic_code code)
{
    const bool unset = refuses(load_with(document, root, following(false)), code);
    const bool set   = refuses(load_with(document, root, following(true)), code);
    return unset && set;
}

std::vector<std::string> linked_spellings(const std::filesystem::path &ws, const std::string &leaf)
{
    return {(ws / leaf).generic_string(), (ws / "p" / leaf).generic_string(), "$(find p)/../" + leaf};
}

}

TEST_CASE("a mesh spelled through a link in a directory layer's directories is followed only when outside links are followed", "[urdf][load][mesh][layer][link]")
{
    const include_tree::tree held;
    const std::filesystem::path ws = workspace(held);
    if(!links_elsewhere(held, ws, "linked.stl", "solid z\nendsolid z\n"))
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }
    const std::filesystem::path target = held.root() / "elsewhere" / "z.stl";
    for(const std::string &filename : linked_spellings(ws, "linked.stl"))
    {
        INFO(filename);
        const std::filesystem::path document = beside_root_fixture::mesh_document(held, filename);
        CHECK(refuses(load_with(document, ws, following(false)), meios::diagnostic_code::uncontained_asset));
        CHECK(beside_root_fixture::resolves_to(shown(load_with(document, ws, following(true))), target));
    }
    const std::filesystem::path direct = beside_root_fixture::mesh_document(held, target.generic_string());
    CHECK(refuses(load_with(direct, ws, following(true)), meios::diagnostic_code::uncontained_asset));
}

#ifdef MEIOS_HAS_YAML

TEST_CASE("an auxiliary document spelled through a link in a directory layer's directories is followed only when outside links are followed", "[urdf][load][yaml][layer][link]")
{
    const include_tree::tree held;
    const std::filesystem::path ws = workspace(held);
    if(!links_elsewhere(held, ws, "linked.yaml", "name: elsewhere\n"))
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }
    for(const std::string &spec : linked_spellings(ws, "linked.yaml"))
    {
        INFO(spec);
        const std::filesystem::path document = beside_root_fixture::yaml_document(held, "doc/robot.xacro", spec);
        CHECK(refuses(load_with(document, ws, following(false)), meios::diagnostic_code::unresolved_asset));
        CHECK(beside_root_fixture::loads_link(shown(load_with(document, ws, following(true))), "elsewhere"));
    }
    const std::filesystem::path direct = beside_root_fixture::yaml_document(held, "doc/robot.xacro", (held.root() / "elsewhere" / "z.yaml").generic_string());
    CHECK(refuses(load_with(direct, ws, following(true)), meios::diagnostic_code::unresolved_asset));
}

#endif

TEST_CASE("a mesh or an auxiliary document under the lexical form of a directory layer root spelled through a link's parent step refuses even when outside links are followed",
          "[urdf][load][mesh][yaml][layer][link]")
{
    const include_tree::tree held;
    const std::filesystem::path root = through_parent_step(held);
    if(root.empty())
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }
    const std::filesystem::path top = held.root();
    CHECK(refused_either_way(beside_root_fixture::mesh_document(held, (top / "a" / "ws" / "secret.stl").generic_string()), root, meios::diagnostic_code::uncontained_asset));
    const std::filesystem::path mesh = beside_root_fixture::mesh_document(held, (top / "b" / "ws" / "linked.stl").generic_string());
    CHECK(refuses(load_with(mesh, root, following(false)), meios::diagnostic_code::uncontained_asset));
    CHECK(beside_root_fixture::resolves_to(shown(load_with(mesh, root, following(true))), top / "elsewhere" / "z.stl"));
    const std::filesystem::path found_mesh = beside_root_fixture::mesh_document(held, "$(find p)/../linked.stl");
    CHECK(refuses(load_with(found_mesh, root, following(false)), meios::diagnostic_code::uncontained_asset));
    CHECK(beside_root_fixture::resolves_to(shown(load_with(found_mesh, root, following(true))), top / "elsewhere" / "z.stl"));
#ifdef MEIOS_HAS_YAML
    const std::filesystem::path plain = beside_root_fixture::yaml_document(held, "doc/robot.xacro", (top / "a" / "ws" / "secret.yaml").generic_string());
    CHECK(refused_either_way(plain, root, meios::diagnostic_code::unresolved_asset));
    const std::filesystem::path yaml = beside_root_fixture::yaml_document(held, "doc/robot.xacro", (top / "b" / "ws" / "linked.yaml").generic_string());
    CHECK(refuses(load_with(yaml, root, following(false)), meios::diagnostic_code::unresolved_asset));
    CHECK(beside_root_fixture::loads_link(shown(load_with(yaml, root, following(true))), "elsewhere"));
    const std::filesystem::path found_yaml = beside_root_fixture::yaml_document(held, "doc/robot.xacro", "$(find p)/../linked.yaml");
    CHECK(refuses(load_with(found_yaml, root, following(false)), meios::diagnostic_code::unresolved_asset));
    CHECK(beside_root_fixture::loads_link(shown(load_with(found_yaml, root, following(true))), "elsewhere"));
#endif
}
