#include "xacro_include_tree.h"
#include "load_beside_root_fixture.h"

#include <meios/urdf.h>

#include <meios/diagnostic/diagnostic_code.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <filesystem>

using beside_root_fixture::rooted;
using beside_root_fixture::loads_link;
using beside_root_fixture::load_outcome;
using beside_root_fixture::resolves_to;
using beside_root_fixture::mesh_document;

namespace
{

bool refused_with(const load_outcome &loaded, meios::diagnostic_code code)
{
    return !loaded.has_value() && loaded.error().code == code;
}

bool refuses_naming(const load_outcome &loaded, meios::diagnostic_code code, const std::string &spelling)
{
    return !loaded.has_value() && loaded.error().code == code && loaded.error().message.find('"' + spelling + '"') != std::string::npos;
}

std::filesystem::path including(const include_tree::tree &held, const std::string &spelling)
{
    held.write("root/c.xacro", include_tree::binds("root_copy"));
    return held.write("doc/top.xacro", include_tree::reads_leaf(spelling));
}

}

TEST_CASE("an include naming a missing directory before a parent step refuses on POSIX and reads the file beside the document on Windows", "[urdf][load][include]")
{
    const include_tree::tree held;
    held.write("doc/c.xacro", include_tree::binds("beside"));
    const std::filesystem::path document = including(held, "nonexist/../c.xacro");

    for(const meios::load_options &options : { meios::load_options{}, rooted(held, false) })
    {
        const load_outcome loaded = meios::load(document, options);
        if constexpr(include_tree::reduces_parent_lexically)
            REQUIRE(loads_link(loaded, "beside"));
        else
            REQUIRE(refuses_naming(loaded, meios::diagnostic_code::unresolved_include, "nonexist/../c.xacro"));
    }
}

TEST_CASE("an include naming a missing directory before a parent step into a sibling directory refuses on POSIX and reads the sibling on Windows", "[urdf][load][include]")
{
    const include_tree::tree held;
    held.write("doc/urdf/c.xacro", include_tree::binds("sibling"));
    const std::filesystem::path document = including(held, "zz/../urdf/c.xacro");

    const load_outcome loaded = meios::load(document, meios::load_options{});
    if constexpr(include_tree::reduces_parent_lexically)
        REQUIRE(loads_link(loaded, "sibling"));
    else
        REQUIRE(refuses_naming(loaded, meios::diagnostic_code::unresolved_include, "zz/../urdf/c.xacro"));
}

TEST_CASE("an include naming a missing directory deeper before its parent steps refuses on POSIX and reads the file beside the document on Windows", "[urdf][load][include]")
{
    const include_tree::tree held;
    held.write("doc/c.xacro", include_tree::binds("beside"));
    const std::filesystem::path document = including(held, "nonexist/sub/../../c.xacro");

    const load_outcome loaded = meios::load(document, meios::load_options{});
    if constexpr(include_tree::reduces_parent_lexically)
        REQUIRE(loads_link(loaded, "beside"));
    else
        REQUIRE(refuses_naming(loaded, meios::diagnostic_code::unresolved_include, "nonexist/sub/../../c.xacro"));
}

TEST_CASE("an include naming an existing directory before a parent step reads the file beside the document", "[urdf][load][include]")
{
    const include_tree::tree held;
    held.write("doc/c.xacro", include_tree::binds("beside"));
    held.write("doc/urdf/other.xacro", include_tree::binds("other"));
    const std::filesystem::path document = including(held, "urdf/../c.xacro");

    REQUIRE(loads_link(meios::load(document, meios::load_options{}), "beside"));
}

TEST_CASE("a mesh naming a missing directory before a parent step is unresolved on POSIX and resolves beside the document on Windows", "[urdf][load][mesh]")
{
    const include_tree::tree held;
    const std::filesystem::path mesh = held.write("doc/a.stl", "solid a\nendsolid a\n");
    held.write("root/a.stl", "solid a\nendsolid a\n");
    const std::filesystem::path document = mesh_document(held, "nonexist/../a.stl");

    const load_outcome loaded = meios::load(document, rooted(held, false));
    if constexpr(include_tree::reduces_parent_lexically)
        REQUIRE(resolves_to(loaded, mesh));
    else
        REQUIRE(refused_with(loaded, meios::diagnostic_code::unresolved_asset));
}

TEST_CASE("a package include naming a missing directory before a parent step refuses on POSIX and reads the package's file on Windows", "[urdf][load][include][package]")
{
    const include_tree::tree held;
    held.write("root/p/a.xacro", include_tree::binds("p_a"));
    const std::filesystem::path document = held.write("doc/top.xacro", include_tree::reads_leaf("package://p/sub/../a.xacro"));

    const load_outcome loaded = meios::load(document, rooted(held, false));
    if constexpr(include_tree::reduces_parent_lexically)
        REQUIRE(loads_link(loaded, "p_a"));
    else
        REQUIRE(refuses_naming(loaded, meios::diagnostic_code::unresolved_include, "sub/../a.xacro"));
}

TEST_CASE("a package include naming an existing directory before a parent step reads the package's file", "[urdf][load][include][package]")
{
    const include_tree::tree held;
    held.write("root/p/a.xacro", include_tree::binds("p_a"));
    std::filesystem::create_directories(held.root() / "root" / "p" / "real");
    const std::filesystem::path document = held.write("doc/top.xacro", include_tree::reads_leaf("package://p/real/../a.xacro"));

    REQUIRE(loads_link(meios::load(document, rooted(held, false)), "p_a"));
}

#ifdef MEIOS_HAS_YAML

TEST_CASE("an auxiliary document naming a missing directory before a parent step refuses on POSIX and reads the file beside the document on Windows, and no configured root's copy stands in",
          "[urdf][load][yaml]")
{
    const include_tree::tree held;
    held.write("doc/v.yaml", "name: beside\n");
    held.write("root/v.yaml", "name: root_copy\n");
    const std::filesystem::path document = beside_root_fixture::yaml_document(held, "doc/robot.xacro", "nonexist/../v.yaml");

    const load_outcome loaded = meios::load(document, rooted(held, false));
    if constexpr(include_tree::reduces_parent_lexically)
        REQUIRE(loads_link(loaded, "beside"));
    else
        REQUIRE(refused_with(loaded, meios::diagnostic_code::unresolved_asset));
}

#endif
