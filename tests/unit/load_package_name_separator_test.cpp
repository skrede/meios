#include "xacro_include_tree.h"

#include <meios/io.h>
#include <meios/urdf.h>

#include <meios/diagnostic/diagnostic_code.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <cstdint>
#include <variant>
#include <algorithm>
#include <filesystem>
#include <string_view>

namespace
{

using load_outcome = meios::expected<meios::load_result, meios::load_error>;

constexpr std::string_view separator_cause = "this name holds a path separator";

load_outcome load_in(const include_tree::tree &held, std::string_view body)
{
    const std::filesystem::path document = held.write("doc/robot.xacro", include_tree::robot(body));
    meios::urdf_load_options opts;
    opts.package_roots = {held.root() / "R"};
    return meios::load_urdf(document, opts);
}

void hold_packages(const include_tree::tree &held)
{
    held.write("R/a\\b/a.xacro", include_tree::binds("backslashed"));
    held.write("R/a/b/a.xacro", include_tree::binds("nested"));
    held.write("R/\\a/a.xacro", include_tree::binds("backslashed"));
    held.write("R/p/urdf/a.xacro", include_tree::binds("from_package"));
    held.write("R/a\\b/v.yaml", "k: backslashed\n");
    held.write("R/p/v.yaml", "k: from_package\n");
    held.write("R/a\\b/meshes/a.stl", "solid a\nendsolid a\n");
    held.write("R/p/meshes/a.stl", "solid a\nendsolid a\n");
}

bool refuses(const load_outcome &loaded, meios::diagnostic_code code, std::string_view cause = separator_cause)
{
    if(loaded)
        return false;
    UNSCOPED_INFO(static_cast<std::int32_t>(loaded.error().code) << ": " << loaded.error().message);
    return loaded.error().code == code && loaded.error().message.find(cause) != std::string::npos;
}

#ifdef MEIOS_HAS_YAML
bool refuses_having_logged(const load_outcome &loaded, meios::diagnostic_code code)
{
    if(loaded)
        return false;
    return std::ranges::any_of(loaded.error().diagnostics,
                               [&](const meios::captured_diagnostic &one) { return one.code == code && one.message.find(separator_cause) != std::string::npos; });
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
    const std::string named = "<xacro:property name=\"name\" value=\"a\\b\"/><xacro:property name=\"spec\" value=\"package://a\\b/v.yaml\"/>";
    return named + "<link name=\"${xacro.load_yaml(" + std::string(spec) + ")['k']}\"/>";
}
#endif

std::string mesh_link(std::string_view filename)
{
    return "<link name=\"base\"><visual><geometry><mesh filename=\"" + std::string(filename) + "\"/></geometry></visual></link>";
}

std::string including(std::string_view filename)
{
    return include_tree::include(filename) + "<link name=\"${leaf}\"/>";
}

}

TEST_CASE("an include whose package URL holds a backslash in its package name refuses on every host", "[urdf][load][include]")
{
    const include_tree::tree held;
    hold_packages(held);

    for(std::string_view filename : {"package://a\\b/a.xacro", "package://\\a/a.xacro"})
    {
        INFO(filename);
        CHECK(refuses(load_in(held, including(filename)), meios::diagnostic_code::unresolved_include));
    }
    CHECK(only_link(load_in(held, including("package://p/urdf/a.xacro"))) == "from_package");
    CHECK(refuses(load_in(held, including("package://./a.xacro")), meios::diagnostic_code::unresolved_include, "this name is only dots"));
}

TEST_CASE("a find written with a backslash in its package name reads the directory of that name where a backslash does not separate paths, "
          "while its package reference refuses on every platform",
          "[urdf][load][include]")
{
    const include_tree::tree held;
    hold_packages(held);

    const load_outcome named    = load_in(held, "<link name=\"$(find a\\b)\"/>");
    const load_outcome included = load_in(held, including("$(find a\\b)/a.xacro"));
    if constexpr(std::filesystem::path::preferred_separator == '\\')
    {
        CHECK(refuses(named, meios::diagnostic_code::unresolved_find));
        CHECK(refuses(included, meios::diagnostic_code::unresolved_find));
    }
    else
    {
        CHECK(only_link(named) == (held.root() / "R" / "a\\b").string());
        CHECK(only_link(included) == "backslashed");
    }
    CHECK(refuses(load_in(held, including("package://a\\b/a.xacro")), meios::diagnostic_code::unresolved_include));
}

TEST_CASE("a mesh whose package URL holds a backslash in its package name is a malformed URL on every host", "[urdf][load][mesh]")
{
    const include_tree::tree held;
    hold_packages(held);

    CHECK(refuses(load_in(held, mesh_link("package://a\\b/meshes/a.stl")), meios::diagnostic_code::malformed_asset_uri));
    const load_outcome meshed = load_in(held, mesh_link("package://p/meshes/a.stl"));
    REQUIRE(meshed.has_value());
    const auto *mesh = std::get_if<meios::mesh<>>(&meshed->robot.links.front().visuals.front().geom.shape);
    REQUIRE(mesh != nullptr);
    REQUIRE(mesh->resolved_path.has_value());
    CHECK(std::filesystem::equivalent(*mesh->resolved_path, held.root() / "R" / "p" / "meshes" / "a.stl"));
}

#ifdef MEIOS_HAS_YAML

TEST_CASE("an auxiliary document whose package URL holds a backslash in its package name is malformed, held or computed", "[urdf][load][yaml]")
{
    const include_tree::tree held;
    hold_packages(held);

    for(std::string_view spec : {"spec", "'package://' + name + '/v.yaml'", "'$' + '(find ' + name + ')/v.yaml'"})
    {
        INFO(spec);
        CHECK(refuses_having_logged(load_in(held, yaml_link(spec)), meios::diagnostic_code::malformed_asset_uri));
    }
    CHECK(only_link(load_in(held, yaml_link("'package://p/v.yaml'"))) == "from_package");
    const load_outcome quoted = load_in(held, yaml_link("'package://a\\b/v.yaml'"));
    REQUIRE_FALSE(quoted.has_value());
    CHECK(quoted.error().code == meios::diagnostic_code::unsupported_expression);
}

#endif
