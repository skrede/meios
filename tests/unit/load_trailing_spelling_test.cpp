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
#include <cstdint>
#include <filesystem>
#include <string_view>

namespace
{

using meios::diagnostic_code;
using beside_root_fixture::load_outcome;

struct trailing_row
{
    std::string_view document;
    std::string_view spelling;
    diagnostic_code code;
    std::string_view message;
};

// A document beside the package's directories, and one a level below them.
constexpr std::string_view beside = "ws/p/top.xacro";
constexpr std::string_view below  = "ws/p/robot/top.xacro";

load_outcome load_with(const std::filesystem::path &document, const std::filesystem::path &layer, const meios::include_options &includes)
{
    meios::log_sink silent;
    meios::capturing_log_sink log{silent};
    meios::source_stack sources{meios::directory_source{layer, log}};
    meios::urdf_load_options options;
    options.includes = includes;
    return meios::load_urdf(document, options, sources, log);
}

const load_outcome &shown(const load_outcome &loaded)
{
    if(!loaded)
        UNSCOPED_INFO(static_cast<std::int32_t>(loaded.error().code) << ": " << loaded.error().message);
    return loaded;
}

bool refuses(const load_outcome &loaded, diagnostic_code code)
{
    return !shown(loaded) && loaded.error().code == code;
}

std::filesystem::path package_layer(const include_tree::tree &held)
{
    held.write("ws/p/package.xml", "<package format=\"3\"><name>p</name></package>");
    held.write("ws/p/urdf/c.xacro", include_tree::binds("p_urdf_c"));
    held.write("ws/p/meshes/m.stl", "solid m\nendsolid m\n");
    held.write("ws/p/cfg.yaml", "name: cfg\n");
    held.write("ws/p/urdf/cfg.yaml", "name: urdf_cfg\n");
    return held.root() / "ws";
}

load_outcome load_body(std::string_view document, const std::string &body)
{
    const include_tree::tree held;
    const std::filesystem::path layer = package_layer(held);
    return load_with(held.write(std::string(document), body), layer, meios::include_options{});
}

std::string mesh_body(std::string_view filename)
{
    return include_tree::robot("<link name=\"base\"><visual><geometry><mesh filename=\"" + std::string(filename) + "\"/></geometry></visual></link>");
}

void require_refused(const load_outcome &loaded, const trailing_row &row)
{
    INFO("document: " << row.document << ", spelling: " << row.spelling);
    REQUIRE(refuses(loaded, row.code));
    CHECK(loaded.error().message.find(row.message) != std::string::npos);
}

}

TEST_CASE("an include through an element ending in a dot or a space reads nothing on any host", "[urdf][load][include][spelling]")
{
    constexpr trailing_row rows[] = {
            {below, "$(find p)./urdf/c.xacro", diagnostic_code::unresolved_include, "could not resolve"},
            {below, "$(find p) /urdf/c.xacro", diagnostic_code::unresolved_include, "could not resolve"},
            {below, "package://p./urdf/c.xacro", diagnostic_code::unresolved_include, "could not resolve"},
            {below, "../urdf./c.xacro", diagnostic_code::unresolved_include, "could not resolve"},
            {beside, "urdf./c.xacro", diagnostic_code::unresolved_include, "could not resolve"},
            {beside, "urdf /c.xacro", diagnostic_code::unresolved_include, "could not resolve"},
    };
    for(const trailing_row &row : rows)
        require_refused(load_body(row.document, include_tree::reads_leaf(row.spelling)), row);
    CHECK(load_body(below, include_tree::reads_leaf("$(find p)/urdf/c.xacro")).has_value());
}

TEST_CASE("a mesh through an element ending in a dot or a space resolves nothing on any host", "[urdf][load][mesh][spelling]")
{
    constexpr trailing_row rows[] = {
            {below, "$(find p)./meshes/m.stl", diagnostic_code::unresolved_asset, "could not resolve asset"},
            {below, "package://p./meshes/m.stl", diagnostic_code::unresolved_asset, "could not resolve asset"},
            {below, "package://p/meshes./m.stl", diagnostic_code::unresolved_asset, "could not resolve asset"},
            {below, "../meshes./m.stl", diagnostic_code::unresolved_asset, "could not resolve asset"},
            {beside, "meshes./m.stl", diagnostic_code::unresolved_asset, "could not resolve asset"},
    };
    for(const trailing_row &row : rows)
        require_refused(load_body(row.document, mesh_body(row.spelling)), row);
    CHECK(load_body(below, mesh_body("$(find p)/meshes/m.stl")).has_value());
}

TEST_CASE("a mesh or an include spelled with a separator after a file reads nothing on any host", "[urdf][load][spelling]")
{
    constexpr trailing_row meshes[] = {
            {below, "$(find p)/meshes/m.stl/", diagnostic_code::unresolved_asset, "resolve asset"},
            {below, "package://p/meshes/m.stl/", diagnostic_code::unresolved_asset, "resolve asset"},
            {below, "../meshes/m.stl/", diagnostic_code::unresolved_asset, "resolve asset"},
            {beside, "meshes/m.stl/", diagnostic_code::unresolved_asset, "resolve asset"},
    };
    constexpr trailing_row includes[] = {
            {below, "$(find p)/urdf/c.xacro/", diagnostic_code::unresolved_include, "xacro:include could not"},
            {beside, "urdf/c.xacro/", diagnostic_code::unresolved_include, "xacro:include could not"},
    };
    for(const trailing_row &row : meshes)
        require_refused(load_body(row.document, mesh_body(row.spelling)), row);
    for(const trailing_row &row : includes)
        require_refused(load_body(row.document, include_tree::reads_leaf(row.spelling)), row);
}

#ifdef MEIOS_HAS_YAML

TEST_CASE("an auxiliary document through an element ending in a dot or a space reads nothing on any host", "[urdf][load][yaml][spelling]")
{
    constexpr trailing_row rows[] = {
            {below, "$(find p)./cfg.yaml", diagnostic_code::unresolved_asset, "cannot reach"},
            {below, "../../p./cfg.yaml", diagnostic_code::unresolved_asset, "cannot reach"},
            {below, "package://p./cfg.yaml", diagnostic_code::unresolved_asset, "cannot reach"},
            {beside, "urdf./cfg.yaml", diagnostic_code::unresolved_asset, "cannot reach"},
    };
    const auto body = [](std::string_view spec) { return include_tree::robot("<link name=\"${xacro.load_yaml('" + std::string(spec) + "')['name']}\"/>"); };
    for(const trailing_row &row : rows)
        require_refused(load_body(row.document, body(row.spelling)), row);
    CHECK(beside_root_fixture::loads_link(load_body(below, body("$(find p)/cfg.yaml")), "cfg"));
}

#endif
