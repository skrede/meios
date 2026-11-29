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

TEST_CASE("an include naming a missing directory before a parent step refuses though the file beside the document exists", "[urdf][load][include]")
{
    const include_tree::tree held;
    held.write("doc/c.xacro", include_tree::binds("beside"));
    const std::filesystem::path document = including(held, "nonexist/../c.xacro");

    REQUIRE(refuses_naming(meios::load(document, meios::load_options{}), meios::diagnostic_code::unresolved_include, "nonexist/../c.xacro"));
    REQUIRE(refuses_naming(meios::load(document, rooted(held, false)), meios::diagnostic_code::unresolved_include, "nonexist/../c.xacro"));
}

TEST_CASE("an include naming a missing directory before a parent step into a sibling directory refuses", "[urdf][load][include]")
{
    const include_tree::tree held;
    held.write("doc/urdf/c.xacro", include_tree::binds("sibling"));
    const std::filesystem::path document = including(held, "zz/../urdf/c.xacro");

    REQUIRE(refuses_naming(meios::load(document, meios::load_options{}), meios::diagnostic_code::unresolved_include, "zz/../urdf/c.xacro"));
}

TEST_CASE("an include naming a missing directory deeper before its parent steps refuses", "[urdf][load][include]")
{
    const include_tree::tree held;
    held.write("doc/c.xacro", include_tree::binds("beside"));
    const std::filesystem::path document = including(held, "nonexist/sub/../../c.xacro");

    REQUIRE(refuses_naming(meios::load(document, meios::load_options{}), meios::diagnostic_code::unresolved_include, "nonexist/sub/../../c.xacro"));
}

TEST_CASE("an include naming an existing directory before a parent step reads the file beside the document", "[urdf][load][include]")
{
    const include_tree::tree held;
    held.write("doc/c.xacro", include_tree::binds("beside"));
    held.write("doc/urdf/other.xacro", include_tree::binds("other"));
    const std::filesystem::path document = including(held, "urdf/../c.xacro");

    REQUIRE(loads_link(meios::load(document, meios::load_options{}), "beside"));
}

TEST_CASE("a mesh naming a missing directory before a parent step is unresolved though the file beside the document exists", "[urdf][load][mesh]")
{
    const include_tree::tree held;
    const std::filesystem::path mesh = held.write("doc/a.stl", "solid a\nendsolid a\n");
    held.write("root/a.stl", "solid a\nendsolid a\n");
    const std::filesystem::path document = mesh_document(held, "nonexist/../a.stl");

    const load_outcome loaded = meios::load(document, rooted(held, false));
    REQUIRE_FALSE(resolves_to(loaded, mesh));
    REQUIRE_FALSE(loaded.has_value());
    REQUIRE(loaded.error().code == meios::diagnostic_code::unresolved_asset);
}

#ifdef MEIOS_HAS_YAML

TEST_CASE("an auxiliary document naming a missing directory before a parent step refuses, and no configured root's copy stands in", "[urdf][load][yaml]")
{
    const include_tree::tree held;
    held.write("doc/v.yaml", "name: beside\n");
    held.write("root/v.yaml", "name: root_copy\n");
    const std::filesystem::path document = beside_root_fixture::yaml_document(held, "doc/robot.xacro", "nonexist/../v.yaml");

    const load_outcome loaded = meios::load(document, rooted(held, false));
    REQUIRE_FALSE(loads_link(loaded, "root_copy"));
    REQUIRE_FALSE(loaded.has_value());
    REQUIRE(loaded.error().code == meios::diagnostic_code::unresolved_asset);
}

#endif
