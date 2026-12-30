#include "xacro_include_tree.h"
#include "colcon_install_tree.h"

#include <meios/ros/ros_package_source.h>

#include <meios/urdf.h>

#include <meios/io/source_stack.h>

#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/diagnostic_code.h>
#include <meios/diagnostic/capturing_log_sink.h>
#include <meios/diagnostic/captured_diagnostic.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstdint>
#include <utility>
#include <variant>
#include <optional>
#include <algorithm>
#include <filesystem>
#include <string_view>
#include <system_error>

namespace
{

using load_outcome = meios::expected<meios::load_result, meios::load_error>;
using find_read    = std::pair<std::string, std::string>;

struct logged_load
{
    load_outcome outcome;
    bool uncontained_recorded;
};

std::string reading(std::string_view filename)
{
    return include_tree::include(filename) + "<link name=\"${leaf}\"/>";
}

std::vector<find_read> find_led_reads()
{
    std::vector<find_read> reads{{reading("$(find pp)/urdf/c.xacro"), "p_urdf_c"}, {"<xacro:property name=\"d\" value=\"$(find pp)\"/>" + reading("${d}/urdf/c.xacro"), "p_urdf_c"}};
#ifdef MEIOS_HAS_YAML
    reads.emplace_back("<link name=\"${xacro.load_yaml('$(find pp)/config/v.yaml')['name']}\"/>", "y_v");
#endif
    return reads;
}

load_outcome load_through_index(const include_tree::tree &held, const std::filesystem::path &prefix, const std::string &body)
{
    meios::log_sink silent;
    meios::capturing_log_sink log{silent};
    meios::source_stack sources{meios::ros_package_source({}, {prefix}, log)};
    return meios::load_urdf(held.write("doc/robot.xacro", include_tree::robot(body)), meios::urdf_load_options{}, sources, log);
}

std::filesystem::path linked_package_root(const include_tree::tree &held)
{
    held.write("elsewhere/pkg/package.xml", "<package><name>pkg</name></package>");
    held.write("elsewhere/pkg/a.xacro", include_tree::binds("pkg_a"));
    held.write("elsewhere/secret.xacro", include_tree::binds("secret"));
    held.write("elsewhere/secret.yaml", "name: leaked\n");
    const std::filesystem::path src = held.root() / "ws" / "src";
    std::error_code ec;
    std::filesystem::create_directories(src);
    std::filesystem::create_directory_symlink(held.root() / "elsewhere" / "pkg", src / "pkg", ec);
    return ec ? std::filesystem::path{} : src;
}

logged_load load_through_root(const include_tree::tree &held, const std::filesystem::path &root, const std::string &body)
{
    meios::log_sink silent;
    meios::capturing_log_sink log{silent};
    meios::source_stack sources{meios::ros_package_source({root}, {}, log)};
    load_outcome outcome = meios::load_urdf(held.write("doc/robot.xacro", include_tree::robot(body)), meios::urdf_load_options{}, sources, log);
    return {std::move(outcome), std::ranges::count(log.records(), meios::diagnostic_code::uncontained_asset, &meios::captured_diagnostic::code) > 0};
}

std::string only_link(const load_outcome &loaded)
{
    if(!loaded)
    {
        UNSCOPED_INFO(static_cast<std::int32_t>(loaded.error().code) << ": " << loaded.error().message);
        return {};
    }
    return loaded->robot.links.size() == 1 ? loaded->robot.links.front().name : std::string{};
}

std::optional<std::filesystem::path> resolved_mesh(const load_outcome &loaded)
{
    if(!loaded || loaded->robot.links.size() != 1 || loaded->robot.links.front().visuals.size() != 1)
        return std::nullopt;
    const auto *mesh = std::get_if<meios::mesh<>>(&loaded->robot.links.front().visuals.front().geom.shape);
    return mesh != nullptr ? mesh->resolved_path : std::nullopt;
}

std::string mesh_link(std::string_view filename)
{
    return "<link name=\"base\"><visual><geometry><mesh filename=\"" + std::string(filename) + "\"/></geometry></visual></link>";
}

}

TEST_CASE("a file beside the target of a ROS package directory that is a link refuses as uncontained, an include and an auxiliary document alike", "[ros][load][include][yaml][link]")
{
    const include_tree::tree held;
    const std::filesystem::path src = linked_package_root(held);
    if(src.empty())
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }

    const std::filesystem::path elsewhere = held.root() / "elsewhere";
    CHECK(only_link(load_through_root(held, src, reading("$(find pkg)/a.xacro")).outcome) == "pkg_a");
    const logged_load included = load_through_root(held, src, reading((elsewhere / "secret.xacro").generic_string()));
    CHECK((!included.outcome && included.outcome.error().code == meios::diagnostic_code::uncontained_asset));
#ifdef MEIOS_HAS_YAML
    const logged_load read = load_through_root(held, src, "<link name=\"${xacro.load_yaml('" + (elsewhere / "secret.yaml").generic_string() + "')['name']}\"/>");
    CHECK(only_link(read.outcome).empty());
    CHECK(read.uncontained_recorded);
#endif
}

TEST_CASE("a find the ROS layer answers reads its symlink-installed file with no package root, an include, a held find and an auxiliary document alike",
          "[ros][load][include][yaml][link]")
{
    const include_tree::tree held;
    const std::filesystem::path install = colcon_install::isolated(held, {{"pp", {{"urdf/c.xacro", include_tree::binds("p_urdf_c")}, {"config/v.yaml", "name: y_v\n"}}}});
    if(install.empty())
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }

    for(const find_read &read : find_led_reads())
    {
        INFO(read.first);
        CHECK(only_link(load_through_index(held, install / "pp", read.first)) == read.second);
    }
}

TEST_CASE("a find-led mesh the ROS layer answers resolves its symlink-installed file with no package root, as its package reference does", "[ros][load][mesh][link]")
{
    const include_tree::tree held;
    const std::filesystem::path install = colcon_install::isolated(held, {{"pp", {{"meshes/a.stl", "solid a\nendsolid a\n"}}}});
    if(install.empty())
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }

    const std::optional<std::filesystem::path> by_package = resolved_mesh(load_through_index(held, install / "pp", mesh_link("package://pp/meshes/a.stl")));
    const std::optional<std::filesystem::path> by_find    = resolved_mesh(load_through_index(held, install / "pp", mesh_link("$(find pp)/meshes/a.stl")));
    REQUIRE(by_package.has_value());
    REQUIRE(by_find.has_value());
    CHECK(std::filesystem::equivalent(*by_package, *by_find));
    CHECK(std::filesystem::equivalent(*by_find, colcon_install::sources(held, "pp") / "meshes/a.stl"));
}
