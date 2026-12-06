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

using beside_root_fixture::load_outcome;

namespace
{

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

bool linked_trio(const include_tree::tree &held, const std::filesystem::path &directory)
{
    for(const std::string extension : {".xacro", ".stl", ".yaml"})
        if(!include_tree::linked(held.root() / "elsewhere" / ("z" + extension), directory / ("linked" + extension)))
            return false;
    return true;
}

bool readers_tree(const include_tree::tree &held)
{
    held.write("elsewhere/z.xacro", include_tree::binds("elsewhere"));
    held.write("elsewhere/z.stl", "solid z\nendsolid z\n");
    held.write("elsewhere/z.yaml", "name: elsewhere\n");
    held.write("R/p/package.xml", "<package><name>p</name></package>");
    std::filesystem::create_directories(held.root() / "doc");
    std::filesystem::create_directories(held.root() / "other");
    return linked_trio(held, held.root() / "R") && linked_trio(held, held.root() / "R" / "p") && linked_trio(held, held.root() / "doc");
}

std::filesystem::path include_document(const include_tree::tree &held, const std::string &filename)
{
    return held.write("doc/top.xacro", include_tree::robot(include_tree::include(filename) + "<link name=\"${leaf}\"/>"));
}

meios::load_options options_for(const std::filesystem::path &root, meios::link_policy links)
{
    meios::load_options options;
    options.package_roots          = {root};
    options.includes.outside_links = links;
    return options;
}

// The one layer admits none of the spellings, so only the package root and the document's directories can.
load_outcome load_stacked(const include_tree::tree &held, const std::filesystem::path &document, meios::link_policy links)
{
    meios::log_sink silent;
    meios::capturing_log_sink log{silent};
    meios::source_stack sources{meios::directory_source{held.root() / "other", log}};
    return meios::load(document, options_for(held.root() / "R", links), sources, log);
}

template<typename Load>
void check_include(const Load &load, const include_tree::tree &held, const std::string &filename)
{
    INFO("include " << filename);
    const std::filesystem::path document = include_document(held, filename);
    CHECK(refuses(load(document, meios::link_policy::contained), meios::diagnostic_code::uncontained_asset));
    CHECK(beside_root_fixture::loads_link(shown(load(document, meios::link_policy::any)), "elsewhere"));
}

template<typename Load>
void check_mesh(const Load &load, const include_tree::tree &held, const std::string &filename)
{
    INFO("mesh " << filename);
    const std::filesystem::path document = beside_root_fixture::mesh_document(held, filename);
    CHECK(refuses(load(document, meios::link_policy::contained), meios::diagnostic_code::uncontained_asset));
    CHECK(beside_root_fixture::resolves_to(shown(load(document, meios::link_policy::any)), held.root() / "elsewhere" / "z.stl"));
}

template<typename Load>
void check_readers(const Load &load, const include_tree::tree &held, const std::string &stem)
{
    check_include(load, held, stem + ".xacro");
    check_mesh(load, held, stem + ".stl");
#ifdef MEIOS_HAS_YAML
    INFO("auxiliary document " << stem << ".yaml");
    const std::filesystem::path document = beside_root_fixture::yaml_document(held, "doc/robot.xacro", stem + ".yaml");
    CHECK(refuses(load(document, meios::link_policy::contained), meios::diagnostic_code::unresolved_asset));
    CHECK(beside_root_fixture::loads_link(shown(load(document, meios::link_policy::any)), "elsewhere"));
#endif
}

}

TEST_CASE("an absolute mesh or auxiliary document spelled through a link inside a package root or the document's directory is followed only when outside links "
          "are followed, as the include of the same spelling is",
          "[urdf][load][include][mesh][yaml][link]")
{
    const include_tree::tree held;
    if(!readers_tree(held))
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }
    const auto stacked = [&held](const std::filesystem::path &document, meios::link_policy links) { return load_stacked(held, document, links); };
    for(const std::filesystem::path &directory : {held.root() / "R", held.root() / "doc"})
        check_readers(stacked, held, (directory / "linked").generic_string());
}

TEST_CASE("a find-led mesh or auxiliary document through a link in the find's directory is followed only when outside links are followed, as its include is",
          "[urdf][load][include][mesh][yaml][link]")
{
    const include_tree::tree held;
    if(!readers_tree(held))
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }
    const std::filesystem::path root = held.root() / "R";
    const auto rooted                = [&root](const std::filesystem::path &document, meios::link_policy links) { return meios::load(document, options_for(root, links)); };
    check_readers(rooted, held, "$(find p)/linked");
}

TEST_CASE("a relative mesh a package root leads through a link is followed only when outside links are followed", "[urdf][load][include][mesh][yaml][link]")
{
    const include_tree::tree held;
    if(!readers_tree(held))
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }
    const include_tree::working_directory at(held.root());
    const auto rooted = [](const std::filesystem::path &document, meios::link_policy links) { return meios::load(document, options_for("R", links)); };
    check_mesh(rooted, held, "R/linked.stl");
    check_include(rooted, held, (held.root() / "R" / "linked.xacro").generic_string());
#ifdef MEIOS_HAS_YAML
    CHECK(refuses(rooted(beside_root_fixture::yaml_document(held, "doc/robot.xacro", "R/linked.yaml"), meios::link_policy::any), meios::diagnostic_code::unresolved_asset));
#endif
}

TEST_CASE("a spelling outside every directory that admits it refuses for the include, the mesh and the auxiliary document even when outside links are followed",
          "[urdf][load][include][mesh][yaml][link]")
{
    const include_tree::tree held;
    if(!readers_tree(held))
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }
    const std::string outside = (held.root() / "elsewhere" / "z").generic_string();
    CHECK(refuses(load_stacked(held, include_document(held, outside + ".xacro"), meios::link_policy::any), meios::diagnostic_code::uncontained_asset));
    CHECK(refuses(load_stacked(held, beside_root_fixture::mesh_document(held, outside + ".stl"), meios::link_policy::any), meios::diagnostic_code::uncontained_asset));
#ifdef MEIOS_HAS_YAML
    CHECK(refuses(load_stacked(held, beside_root_fixture::yaml_document(held, "doc/robot.xacro", outside + ".yaml"), meios::link_policy::any),
                  meios::diagnostic_code::unresolved_asset));
#endif
}
