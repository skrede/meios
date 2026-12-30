#include "xacro_include_tree.h"

#include <meios/io.h>
#include <meios/urdf.h>

#include <meios/diagnostic/diagnostic_code.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <cstdint>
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
    meios::urdf_load_options opts;
    opts.package_roots = {held.root() / "R"};
    return meios::load_urdf(document, opts);
}

void hold_packages(const include_tree::tree &held)
{
    held.write("a.xacro", include_tree::binds("parent_of_root"));
    held.write("R/a.xacro", include_tree::binds("root_itself"));
    held.write("R/v.yaml", "k: root_itself\n");
    held.write("R/p/v.yaml", "k: from_package\n");
    held.write("R/a/b/v.yaml", "k: nested\n");
    held.write("R/a\\b/v.yaml", "k: backslashed\n");
    held.write("R/meshes/a.stl", "solid a\nendsolid a\n");
    held.write("R/p/urdf/a.xacro", include_tree::binds("from_package"));
    held.write("R/p/meshes/a.stl", "solid a\nendsolid a\n");
    held.write("R/.p/urdf/a.xacro", include_tree::binds("dotted_package"));
}

constexpr std::string_view dots_cause      = "this name is only dots";
constexpr std::string_view separator_cause = "this name holds a path separator";

bool names_cause(meios::diagnostic_code code, const std::string &message, meios::diagnostic_code wanted, std::string_view cause = dots_cause)
{
    return code == wanted && message.find(cause) != std::string::npos;
}

bool refuses(const load_outcome &loaded, meios::diagnostic_code code)
{
    if(loaded)
        return false;
    UNSCOPED_INFO(static_cast<std::int32_t>(loaded.error().code) << ": " << loaded.error().message);
    return names_cause(loaded.error().code, loaded.error().message, code);
}

#ifdef MEIOS_HAS_YAML
bool refuses_having_logged(const load_outcome &loaded, meios::diagnostic_code code, std::string_view cause = dots_cause)
{
    if(loaded)
        return false;
    return std::ranges::any_of(loaded.error().diagnostics, [&](const meios::captured_diagnostic &one) { return names_cause(one.code, one.message, code, cause); });
}
#endif

std::string only_link(const load_outcome &loaded)
{
    if(!loaded)
    {
        UNSCOPED_INFO(static_cast<std::int32_t>(loaded.error().code) << ": " << loaded.error().message);
        return {};
    }
    return loaded->robot.links.size() == 1 ? loaded->robot.links.front().name : std::string{};
}

#ifdef MEIOS_HAS_YAML
std::string yaml_link(std::string_view spec)
{
    return "<link name=\"${xacro.load_yaml(" + std::string(spec) + ")['k']}\"/>";
}
#endif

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
        CHECK(refuses_having_logged(load_in(held, yaml_link("'" + std::string(spec) + "'")), meios::diagnostic_code::malformed_asset_uri));
    }
}

TEST_CASE("an auxiliary find spec computed at run time naming its package by dots alone is malformed", "[urdf][load][yaml]")
{
    const include_tree::tree held;
    hold_packages(held);

    for(std::string_view spec : {"'$' + '(find .)/v.yaml'", "'$' + '(find ..)/R/v.yaml'", "'$' + '(find ...)/v.yaml'"})
    {
        INFO(spec);
        CHECK(refuses_having_logged(load_in(held, yaml_link(spec)), meios::diagnostic_code::malformed_asset_uri));
    }
    CHECK(only_link(load_in(held, yaml_link("'$' + '(find p)/v.yaml'"))) == "from_package");
    CHECK(refuses_having_logged(load_in(held, yaml_link("'$(find .)/v.yaml'")), meios::diagnostic_code::unresolved_find));
}

TEST_CASE("an auxiliary find spec computed at run time whose package holds a path separator is malformed", "[urdf][load][yaml]")
{
    const include_tree::tree held;
    hold_packages(held);

    for(std::string_view spec : {"'$' + '(find a/b)/v.yaml'", "'$' + '(find p/..)/v.yaml'", "'$' + '(find ' + name + ')/v.yaml'"})
    {
        INFO(spec);
        const std::string body = "<xacro:property name=\"name\" value=\"a\\b\"/>" + yaml_link(spec);
        CHECK(refuses_having_logged(load_in(held, body), meios::diagnostic_code::malformed_asset_uri, separator_cause));
    }
    CHECK(only_link(load_in(held, yaml_link("'package://p/v.yaml'"))) == "from_package");
}

#endif
