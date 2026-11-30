#include "xacro_include_tree.h"

#include <meios/io.h>
#include <meios/urdf.h>

#include <meios/diagnostic/diagnostic_code.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <variant>
#include <optional>
#include <algorithm>
#include <filesystem>
#include <string_view>

namespace
{

using load_outcome = meios::expected<meios::load_result, meios::load_error>;

load_outcome load_in(const include_tree::tree &held, std::string_view body)
{
    const std::filesystem::path document = held.write("doc/robot.xacro", include_tree::robot(body));
    meios::load_options opts;
    opts.package_roots = {held.root() / "R"};
    return meios::load(document, opts);
}

void hold_packages(const include_tree::tree &held)
{
    held.write("a.xacro", include_tree::binds("parent_of_root"));
    held.write("R/a.xacro", include_tree::binds("root_itself"));
    held.write("R/v.yaml", "k: root_itself\n");
    held.write("R/meshes/a.stl", "solid a\nendsolid a\n");
    held.write("R/p/urdf/a.xacro", include_tree::binds("from_package"));
    held.write("R/p/meshes/a.stl", "solid a\nendsolid a\n");
    held.write("R/.p/urdf/a.xacro", include_tree::binds("dotted_package"));
}

bool names_dots(meios::diagnostic_code code, const std::string &message, meios::diagnostic_code wanted)
{
    return code == wanted && message.find("this name is only dots") != std::string::npos;
}

bool refuses(const load_outcome &loaded, meios::diagnostic_code code)
{
    if(loaded)
        return false;
    UNSCOPED_INFO(static_cast<int>(loaded.error().code) << ": " << loaded.error().message);
    return names_dots(loaded.error().code, loaded.error().message, code);
}

bool refuses_having_logged(const load_outcome &loaded, meios::diagnostic_code code)
{
    if(loaded)
        return false;
    return std::ranges::any_of(loaded.error().diagnostics, [code](const meios::captured_diagnostic &one) { return names_dots(one.code, one.message, code); });
}

std::string only_link(const load_outcome &loaded)
{
    if(!loaded)
    {
        UNSCOPED_INFO(static_cast<int>(loaded.error().code) << ": " << loaded.error().message);
        return {};
    }
    return loaded->robot.links.size() == 1 ? loaded->robot.links.front().name : std::string{};
}

std::string mesh_link(std::string_view filename)
{
    return "<link name=\"base\"><visual><geometry><mesh filename=\"" + std::string(filename) + "\"/></geometry></visual></link>";
}

}

TEST_CASE("an include whose package URL names its package by dots alone names neither a root nor its parent", "[urdf][load][include]")
{
    const include_tree::tree held;
    hold_packages(held);

    for(std::string_view filename : {"package://./a.xacro", "package://../a.xacro", "package://.../a.xacro"})
    {
        INFO(filename);
        CHECK(refuses(load_in(held, include_tree::include(filename) + "<link name=\"${leaf}\"/>"), meios::diagnostic_code::unresolved_include));
    }
}

TEST_CASE("a mesh whose package URL names its package by dots alone is a malformed URL", "[urdf][load][mesh]")
{
    const include_tree::tree held;
    hold_packages(held);

    for(std::string_view filename : {"package://./meshes/a.stl", "package://../R/meshes/a.stl"})
    {
        INFO(filename);
        CHECK(refuses(load_in(held, mesh_link(filename)), meios::diagnostic_code::malformed_asset_uri));
    }
}

TEST_CASE("a package URL naming its package by its name still reads, a name opening on a dot included", "[urdf][load][include][mesh]")
{
    const include_tree::tree held;
    hold_packages(held);

    CHECK(only_link(load_in(held, include_tree::include("package://p/urdf/a.xacro") + "<link name=\"${leaf}\"/>")) == "from_package");
    CHECK(only_link(load_in(held, include_tree::include("package://.p/urdf/a.xacro") + "<link name=\"${leaf}\"/>")) == "dotted_package");
    const load_outcome meshed = load_in(held, mesh_link("package://p/meshes/a.stl"));
    REQUIRE(meshed.has_value());
    const auto *mesh = std::get_if<meios::mesh<>>(&meshed->robot.links.front().visuals.front().geom.shape);
    REQUIRE(mesh != nullptr);
    REQUIRE(mesh->resolved_path.has_value());
    CHECK(std::filesystem::equivalent(*mesh->resolved_path, held.root() / "R" / "p" / "meshes" / "a.stl"));
}

#ifdef MEIOS_HAS_YAML

TEST_CASE("an auxiliary document whose package URL names its package by dots alone is a malformed URL", "[urdf][load][yaml]")
{
    const include_tree::tree held;
    hold_packages(held);

    for(std::string_view spec : {"package://./v.yaml", "package://../R/v.yaml"})
    {
        INFO(spec);
        CHECK(refuses_having_logged(load_in(held, "<link name=\"${xacro.load_yaml('" + std::string(spec) + "')['k']}\"/>"), meios::diagnostic_code::malformed_asset_uri));
    }
}

#endif
