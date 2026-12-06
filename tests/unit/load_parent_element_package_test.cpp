#include "xacro_include_tree.h"
#include "load_beside_root_fixture.h"

#include <meios/urdf.h>

#include <meios/io/source_stack.h>
#include <meios/io/memory_source.h>

#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/diagnostic_code.h>
#include <meios/diagnostic/capturing_log_sink.h>

#include <catch2/catch_test_macros.hpp>

#include <utility>
#include <filesystem>

#ifdef MEIOS_HAS_YAML

using beside_root_fixture::rooted;
using beside_root_fixture::loads_link;
using beside_root_fixture::load_outcome;
using beside_root_fixture::resolves_to;
using beside_root_fixture::mesh_document;
using beside_root_fixture::yaml_document;

namespace
{

bool refused_with(const load_outcome &loaded, meios::diagnostic_code code)
{
    return !loaded.has_value() && loaded.error().code == code;
}

}

TEST_CASE("a package auxiliary document naming a missing directory before a parent step refuses on POSIX and reads the package's file on Windows, and no later root's copy stands in",
          "[urdf][load][yaml][package]")
{
    const include_tree::tree held;
    held.write("root/p/v.yaml", "name: pv\n");
    held.write("other/p/v.yaml", "name: other_copy\n");
    std::filesystem::create_directories(held.root() / "other" / "p" / "sub");
    const std::filesystem::path document = yaml_document(held, "doc/robot.xacro", "package://p/sub/../v.yaml");
    meios::load_options options;
    options.package_roots = {held.root() / "root", held.root() / "other"};

    const load_outcome loaded = meios::load(document, options);
    if constexpr(include_tree::reduces_parent_lexically)
        REQUIRE(loads_link(loaded, "pv"));
    else
        REQUIRE(refused_with(loaded, meios::diagnostic_code::unresolved_asset));
}

TEST_CASE("a package auxiliary document naming an existing directory before a parent step reads the package's file", "[urdf][load][yaml][package]")
{
    const include_tree::tree held;
    held.write("root/p/v.yaml", "name: pv\n");
    std::filesystem::create_directories(held.root() / "root" / "p" / "sub");
    const std::filesystem::path document = yaml_document(held, "doc/robot.xacro", "package://p/sub/../v.yaml");

    REQUIRE(loads_link(meios::load(document, rooted(held, meios::link_policy::contained)), "pv"));
}

TEST_CASE("a package auxiliary document a byte-serving layer holds reads a parent step after a missing directory lexically", "[urdf][load][yaml][package][source]")
{
    const include_tree::tree held;
    const std::filesystem::path document = yaml_document(held, "doc/robot.xacro", "package://p/sub/../v.yaml");
    meios::log_sink silent;
    meios::capturing_log_sink log{silent};
    meios::memory_source served{log};
    served.add("p", "v.yaml", "name: pv\n");
    meios::source_stack sources{std::move(served)};

    REQUIRE(loads_link(meios::load(document, meios::load_options{}, sources, log), "pv"));
}

TEST_CASE("a package root spelled through a missing directory before a parent step refuses a package mesh, include and auxiliary document holding a parent step on POSIX",
          "[urdf][load][package]")
{
    const include_tree::tree held;
    const std::filesystem::path mesh = held.write("R/p/meshes/m.stl", "solid m\nendsolid m\n");
    held.write("R/p/a.xacro", include_tree::binds("p_a"));
    held.write("R/p/v.yaml", "name: pv\n");
    std::filesystem::create_directories(held.root() / "R" / "p" / "sub");
    meios::load_options options;
    options.package_roots = {held.root() / "nonexist" / ".." / "R"};

    const load_outcome meshed   = meios::load(mesh_document(held, "package://p/sub/../meshes/m.stl"), options);
    const load_outcome included = meios::load(held.write("doc/top.xacro", include_tree::reads_leaf("package://p/sub/../a.xacro")), options);
    const load_outcome read     = meios::load(yaml_document(held, "doc/auxiliary.xacro", "package://p/sub/../v.yaml"), options);
    if constexpr(include_tree::reduces_parent_lexically)
    {
        CHECK(resolves_to(meshed, mesh));
        CHECK(loads_link(included, "p_a"));
        CHECK(loads_link(read, "pv"));
    }
    else
    {
        CHECK(refused_with(meshed, meios::diagnostic_code::unresolved_asset));
        CHECK(refused_with(included, meios::diagnostic_code::unresolved_include));
        CHECK(refused_with(read, meios::diagnostic_code::unresolved_asset));
    }
}

#endif
