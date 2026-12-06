#include "xacro_include_tree.h"
#include "load_beside_root_fixture.h"
#include "load_layer_followed_fixture.h"

#include <meios/urdf.h>

#include <meios/io/source_stack.h>

#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/diagnostic_code.h>
#include <meios/diagnostic/capturing_log_sink.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string_view>

namespace
{

using namespace layer_followed;

load_outcome load_as(const std::filesystem::path &document, admitting kind, const std::filesystem::path &ws, meios::link_policy links)
{
    if(kind == admitting::layer)
        return load_with(document, ws, following(links));
    meios::log_sink silent;
    meios::capturing_log_sink log{silent};
    meios::source_stack sources;
    meios::load_options options;
    if(kind == admitting::root)
        options.package_roots = {ws};
    options.includes = following(links);
    return meios::load(document, options, sources, log);
}

// Where the platform takes a parent step lexically the landing names a file that is absent or outside, so only the refusal is asserted there.
bool refuses_where_walked(const load_outcome &loaded, meios::diagnostic_code code)
{
    return !shown(loaded) && (include_tree::reduces_parent_lexically || loaded.error().code == code);
}

std::filesystem::path mesh_at(const include_tree::tree &held, const std::string &at, const std::string &filename)
{
    return held.write(at, include_tree::robot("<link name=\"base\"><visual><geometry><mesh filename=\"" + filename + "\"/></geometry></visual></link>"));
}

bool beside_tree(const include_tree::tree &held)
{
    held.write("b/ws/secret.stl", "solid s\nendsolid s\n");
    held.write("b/ws/secret.yaml", "name: secret\n");
    std::filesystem::create_directories(held.root() / "a" / "ws");
    return directory_link(held.root() / "b" / "c", held.root() / "a" / "link");
}

bool bounded_tree(const include_tree::tree &held)
{
    const std::filesystem::path top = held.root();
    for(const std::string leaf : {"b/c/near", "outside"})
    {
        held.write(leaf + ".stl", "solid s\nendsolid s\n");
        held.write(leaf + ".yaml", "name: " + std::filesystem::path(leaf).filename().string() + "\n");
    }
    std::filesystem::create_directories(top / "a" / "ws");
    return directory_link(top / "b" / "c" / "d", top / "a" / "ws" / "l") && directory_link(top / "b" / "c" / "d", top / "a" / "doc" / "l");
}

void require_bounded(const include_tree::tree &held, admitting kind, std::string_view leaf, bool followed)
{
    const std::filesystem::path ws = held.root() / "a" / "ws";
    const std::string spelling     = (kind == admitting::document ? held.root() / "a" / "doc" : ws).generic_string() + "/" + std::string(leaf);
    INFO(kind_names[static_cast<std::size_t>(kind)] << ": " << spelling);
    const std::filesystem::path mesh = mesh_at(held, "a/doc/robot.xacro", spelling + ".stl");
    const bool walked_near = followed && !include_tree::reduces_parent_lexically;
    CHECK(refuses_where_walked(load_as(mesh, kind, ws, meios::link_policy::contained), meios::diagnostic_code::uncontained_asset));
    CHECK(refuses_where_walked(load_as(mesh, kind, ws, meios::link_policy::follow), meios::diagnostic_code::uncontained_asset));
    if(!walked_near)
        CHECK(refuses_where_walked(load_as(mesh, kind, ws, meios::link_policy::any), meios::diagnostic_code::uncontained_asset));
    else
        CHECK(beside_root_fixture::resolves_to(shown(load_as(mesh, kind, ws, meios::link_policy::any)), held.root() / "b" / "c" / "near.stl"));
#ifdef MEIOS_HAS_YAML
    const std::filesystem::path yaml = beside_root_fixture::yaml_document(held, "a/doc/robot.xacro", spelling + ".yaml");
    CHECK(refuses_where_walked(load_as(yaml, kind, ws, meios::link_policy::contained), meios::diagnostic_code::unresolved_asset));
    CHECK(refuses_where_walked(load_as(yaml, kind, ws, meios::link_policy::follow), meios::diagnostic_code::unresolved_asset));
    if(!walked_near)
        CHECK(refuses_where_walked(load_as(yaml, kind, ws, meios::link_policy::any), meios::diagnostic_code::unresolved_asset));
    else
        CHECK(beside_root_fixture::loads_link(shown(load_as(yaml, kind, ws, meios::link_policy::any)), "near"));
#endif
}

}

TEST_CASE("a mesh or an auxiliary document spelled through a link's parent step outside every admitting directory refuses where the platform walks the step, "
          "even when outside links are followed",
          "[urdf][load][mesh][yaml][layer][link]")
{
    const include_tree::tree held;
    if(!beside_tree(held))
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }
    const std::string spelling       = (held.root() / "a" / "link").generic_string() + "/../ws/secret";
    const std::filesystem::path mesh = beside_root_fixture::mesh_document(held, spelling + ".stl");
#ifdef MEIOS_HAS_YAML
    const std::filesystem::path yaml = beside_root_fixture::yaml_document(held, "doc/auxiliary.xacro", spelling + ".yaml");
#endif
    for(const admitting kind : {admitting::layer, admitting::root})
        for(const meios::link_policy links : {meios::link_policy::contained, meios::link_policy::follow, meios::link_policy::any})
        {
            INFO(kind_names[static_cast<std::size_t>(kind)] << ", link level: " << static_cast<std::int32_t>(links));
            CHECK(refuses_where_walked(load_as(mesh, kind, held.root() / "a" / "ws", links), meios::diagnostic_code::uncontained_asset));
#ifdef MEIOS_HAS_YAML
            CHECK(refuses_where_walked(load_as(yaml, kind, held.root() / "a" / "ws", links), meios::diagnostic_code::unresolved_asset));
#endif
        }
}

TEST_CASE("a mesh or an auxiliary document climbing out of a link inside an admitting directory is followed only to a landing beneath the parent of the link's "
          "target, even when outside links are followed",
          "[urdf][load][mesh][yaml][layer][link]")
{
    const include_tree::tree held;
    if(!bounded_tree(held))
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }
    for(const admitting kind : {admitting::document, admitting::layer, admitting::root})
    {
        require_bounded(held, kind, "l/../near", true);
        require_bounded(held, kind, "l/../../../outside", false);
    }
}

TEST_CASE("a parent step out of a root configured as a link is not inside that root, even when outside links are followed", "[urdf][load][xacro][layer][link]")
{
    const include_tree::tree held;
    for(const std::string at : {"real", "top"})
    {
        held.write(at + "/secret.xacro", include_tree::binds("secret"));
        held.write(at + "/secret.stl", "solid s\nendsolid s\n");
        held.write(at + "/secret.yaml", "name: secret\n");
    }
    const std::filesystem::path root = held.root() / "top" / "alias";
    if(!directory_link(held.root() / "real" / "deep", root))
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }
    const std::string spelling  = root.generic_string() + "/../secret";
    const load_outcome included = load_as(held.write("doc/top.xacro", include_tree::reads_leaf(spelling + ".xacro")), admitting::layer, root, meios::link_policy::any);
    CHECK(refuses_where_walked(included, meios::diagnostic_code::uncontained_asset));
    const std::filesystem::path mesh = beside_root_fixture::mesh_document(held, spelling + ".stl");
#ifdef MEIOS_HAS_YAML
    const std::filesystem::path yaml = beside_root_fixture::yaml_document(held, "doc/auxiliary.xacro", spelling + ".yaml");
#endif
    for(const meios::link_policy links : {meios::link_policy::contained, meios::link_policy::follow, meios::link_policy::any})
    {
        INFO("link level: " << static_cast<std::int32_t>(links));
        CHECK(refuses_where_walked(load_as(mesh, admitting::layer, root, links), meios::diagnostic_code::uncontained_asset));
#ifdef MEIOS_HAS_YAML
        CHECK(refuses_where_walked(load_as(yaml, admitting::layer, root, links), meios::diagnostic_code::unresolved_asset));
#endif
    }
}
