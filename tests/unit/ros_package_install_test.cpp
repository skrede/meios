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
#include <variant>
#include <optional>
#include <algorithm>
#include <filesystem>
#include <string_view>

namespace
{

using load_outcome = meios::expected<meios::load_result, meios::load_error>;

colcon_install::packages pp_and_qq()
{
    return {{"pp", {{"urdf/c.xacro", include_tree::binds("p_urdf_c")}, {"config/v.yaml", "name: y_v\n"}}}, {"qq", {{"urdf/a.xacro", include_tree::binds("q_a")}}}};
}

load_outcome load_through_index(const include_tree::tree &held, const std::filesystem::path &install, std::string_view body, meios::capturing_log_sink &log)
{
    meios::source_stack sources{meios::ros_package_source({}, {install / "pp", install / "qq"}, log)};
    return meios::load_urdf(held.write("doc/robot.xacro", include_tree::robot(body)), meios::urdf_load_options{}, sources, log);
}

load_outcome load_through_prefix(const include_tree::tree &held, const std::filesystem::path &prefix, std::string_view body)
{
    held.write("W/share/ament_index/resource_index/packages/pp", "");
    held.write("W/share/pp/urdf/c.xacro", include_tree::binds("p_urdf_c"));
    const include_tree::working_directory here(held.root());
    meios::log_sink silent;
    meios::capturing_log_sink log{silent};
    meios::source_stack sources{meios::ros_package_source({}, {prefix}, log)};
    return meios::load_urdf(held.write("doc/robot.xacro", include_tree::robot(body)), meios::urdf_load_options{}, sources, log);
}

std::string mesh_link(std::string_view filename)
{
    return "<link name=\"base\"><visual><geometry><mesh filename=\"" + std::string(filename) + "\"/></geometry></visual></link>";
}

std::optional<std::filesystem::path> resolved_mesh(const load_outcome &loaded)
{
    if(!loaded || loaded->robot.links.size() != 1 || loaded->robot.links.front().visuals.size() != 1)
        return std::nullopt;
    const auto *mesh = std::get_if<meios::mesh<>>(&loaded->robot.links.front().visuals.front().geom.shape);
    return mesh != nullptr ? mesh->resolved_path : std::nullopt;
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

}

TEST_CASE("a find include of an isolated symlink install loads through the ament index with no package root", "[ros][load][include][link]")
{
    const include_tree::tree held;
    const std::filesystem::path install = colcon_install::isolated(held, pp_and_qq());
    if(install.empty())
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }

    meios::log_sink silent;
    meios::capturing_log_sink log{silent};
    REQUIRE(only_link(load_through_index(held, install, include_tree::include("$(find pp)/urdf/c.xacro") + "<link name=\"${leaf}\"/>", log)) == "p_urdf_c");
}

TEST_CASE("a find include linked into sources whose manifest names a directory of the package refuses through the ament index as uncontained", "[ros][load][include][link]")
{
    const include_tree::tree held;
    const std::filesystem::path install = colcon_install::isolated(held, pp_and_qq());
    held.write("src/urdf/package.xml", colcon_install::manifest("urdf"));
    const std::filesystem::path target = held.write("src/urdf/x.xacro", include_tree::binds("linked_x"));
    if(install.empty() || !include_tree::linked(target, install / "pp/share/pp/urdf/x.xacro"))
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }

    meios::log_sink silent;
    meios::capturing_log_sink log{silent};
    const load_outcome loaded = load_through_index(held, install, include_tree::include("$(find pp)/urdf/x.xacro") + "<link name=\"${leaf}\"/>", log);
    CHECK(only_link(loaded).empty());
    REQUIRE_FALSE(loaded.has_value());
    CHECK(loaded.error().code == meios::diagnostic_code::uncontained_asset);
}

TEST_CASE("a package mesh of an isolated symlink install resolves through the ament index into its package's sources", "[ros][load][mesh][link]")
{
    const include_tree::tree held;
    const std::filesystem::path install = colcon_install::isolated(held, {{"pp", {{"meshes/a.stl", "solid a\nendsolid a\n"}}}});
    if(install.empty())
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }

    meios::log_sink silent;
    meios::capturing_log_sink log{silent};
    meios::source_stack sources{meios::ros_package_source({}, {install / "pp"}, log)};
    const load_outcome loaded = meios::load_urdf(held.write("doc/robot.xacro", include_tree::robot(mesh_link("package://pp/meshes/a.stl"))), meios::urdf_load_options{}, sources, log);
    const std::optional<std::filesystem::path> mesh = resolved_mesh(loaded);
    REQUIRE(mesh.has_value());
    CHECK(std::filesystem::equivalent(*mesh, colcon_install::sources(held, "pp") / "meshes/a.stl"));
}

TEST_CASE("the ROS layer says it holds a symlink-installed file and names it where its lookup reads it, and says no for a link out of every package's sources", "[ros][sources][link]")
{
    const include_tree::tree held;
    const std::filesystem::path install = colcon_install::isolated(held, {{"pp", {{"meshes/a.stl", "solid a\nendsolid a\n"}}}, {"qq", {{"meshes/b.stl", "solid b\nendsolid b\n"}}}});
    const std::filesystem::path meshes  = install / "pp/share/pp/meshes";
    if(install.empty() || !colcon_install::link_file(colcon_install::sources(held, "qq") / "meshes/b.stl", meshes / "b.stl") ||
       !colcon_install::link_file(held.write("loose/c.stl", "solid c\nendsolid c\n"), meshes / "c.stl"))
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }

    meios::log_sink silent;
    meios::ros_package_source source({}, {install / "pp", install / "qq"}, silent);
    const std::optional<meios::resolved_asset> read  = source.locate("pp", "meshes/a.stl");
    const std::optional<std::filesystem::path> named = source.path_of("pp", "meshes/a.stl");
    REQUIRE((read.has_value() && named.has_value()));
    CHECK(source.answers("pp", "meshes/a.stl"));
    CHECK(std::filesystem::equivalent(*named, read->path()));
    CHECK(source.answers("pp", "meshes/b.stl"));
    CHECK(source.path_of("pp", "meshes/b.stl").has_value());
    CHECK_FALSE(source.answers("pp", "meshes/c.stl"));
    CHECK_FALSE(source.path_of("pp", "meshes/c.stl").has_value());
}

TEST_CASE("the find command through a relative or dotted ament prefix renders the prefix as it was configured", "[ros][load][find]")
{
    const include_tree::tree held;
    const std::filesystem::path dotted = held.root() / "." / "W";

    CHECK(only_link(load_through_prefix(held, "W", "<link name=\"$(find pp)\"/>")) == "W/share/pp");
    CHECK(only_link(load_through_prefix(held, dotted, "<link name=\"$(find pp)\"/>")) == (dotted / "share" / "pp").generic_string());
}

TEST_CASE("an include the find command leads through a relative ament prefix reads its file from a document outside the working directory", "[ros][load][find][include]")
{
    const include_tree::tree held;
    CHECK(only_link(load_through_prefix(held, "W", include_tree::include("$(find pp)/urdf/c.xacro") + "<link name=\"${leaf}\"/>")) == "p_urdf_c");
}

#ifdef MEIOS_HAS_YAML
TEST_CASE("an auxiliary document a find of the ament index names loads through its package's link with no package root", "[ros][load][yaml][link]")
{
    const include_tree::tree held;
    const std::filesystem::path install = colcon_install::isolated(held, pp_and_qq());
    if(install.empty())
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }

    meios::log_sink silent;
    meios::capturing_log_sink log{silent};
    const load_outcome loaded = load_through_index(held, install, "<link name=\"${xacro.load_yaml('$(find pp)/config/v.yaml')['name']}\"/>", log);
    REQUIRE(only_link(loaded) == "y_v");
    CHECK(std::ranges::count(log.records(), meios::diagnostic_code::uncontained_asset, &meios::captured_diagnostic::code) == 0);
}
#endif
