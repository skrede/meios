#include "xacro_include_tree.h"
#include "colcon_install_tree.h"

#include <meios/urdf.h>

#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/diagnostic_code.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <variant>
#include <optional>
#include <filesystem>
#include <string_view>

namespace
{

using load_outcome = meios::expected<meios::load_result, meios::load_error>;

colcon_install::packages pp_and_qq_meshes()
{
    return {{"pp", {{"urdf/c.xacro", include_tree::binds("p_urdf_c")}, {"meshes/a.stl", "solid a\nendsolid a\n"}}},
            {"qq", {{"urdf/x.xacro", include_tree::binds("q_x")}, {"meshes/b.stl", "solid b\nendsolid b\n"}}}};
}

load_outcome load_in(const include_tree::tree &held, const std::filesystem::path &share, const std::string &body, meios::log_sink &log)
{
    meios::load_options opts;
    opts.package_roots = {share};
    return meios::load(held.write("doc/robot.xacro", include_tree::robot(body)), opts, log);
}

load_outcome load_in(const include_tree::tree &held, const std::filesystem::path &share, const std::string &body)
{
    meios::log_sink silent;
    return load_in(held, share, body, silent);
}

std::string mesh_link(std::string_view filename)
{
    return "<link name=\"base\"><visual><geometry><mesh filename=\"" + std::string(filename) + "\"/></geometry></visual></link>";
}

std::optional<std::filesystem::path> resolved_mesh(const load_outcome &loaded)
{
    if(!loaded)
    {
        UNSCOPED_INFO(static_cast<int>(loaded.error().code) << ": " << loaded.error().message);
        return std::nullopt;
    }
    if(loaded->robot.links.size() != 1 || loaded->robot.links.front().visuals.size() != 1)
        return std::nullopt;
    const auto *mesh = std::get_if<meios::mesh<>>(&loaded->robot.links.front().visuals.front().geom.shape);
    return mesh != nullptr ? mesh->resolved_path : std::nullopt;
}

bool refuses(const load_outcome &loaded, meios::diagnostic_code code)
{
    if(loaded)
        return false;
    UNSCOPED_INFO(static_cast<int>(loaded.error().code) << ": " << loaded.error().message);
    return loaded.error().code == code;
}

}

TEST_CASE("a package include of a merged symlink install loads through its package's own link", "[urdf][load][include][link]")
{
    const include_tree::tree held;
    const std::filesystem::path share = colcon_install::merged(held, pp_and_qq_meshes());
    if(share.empty())
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }

    const load_outcome loaded = load_in(held, share, include_tree::include("package://pp/urdf/c.xacro") + "<link name=\"${leaf}\"/>");
    REQUIRE(loaded.has_value());
    REQUIRE(loaded->robot.links.size() == 1);
    CHECK(loaded->robot.links.front().name == "p_urdf_c");
}

TEST_CASE("a package mesh of a merged symlink install resolves to the file its find spelling names", "[urdf][load][mesh][link]")
{
    const include_tree::tree held;
    const std::filesystem::path share = colcon_install::merged(held, pp_and_qq_meshes());
    if(share.empty())
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }

    const std::optional<std::filesystem::path> by_package = resolved_mesh(load_in(held, share, mesh_link("package://pp/meshes/a.stl")));
    const std::optional<std::filesystem::path> by_find    = resolved_mesh(load_in(held, share, mesh_link("$(find pp)/meshes/a.stl")));
    REQUIRE(by_package.has_value());
    REQUIRE(by_find.has_value());
    CHECK(std::filesystem::equivalent(*by_package, *by_find));
    CHECK(std::filesystem::equivalent(*by_package, colcon_install::sources(held, "pp") / "meshes/a.stl"));
}

TEST_CASE("a package reference linked into another package's sources refuses, a mesh as uncontained and an include as unresolved after the rejection", "[urdf][load][include][mesh][link]")
{
    const include_tree::tree held;
    const std::filesystem::path share = colcon_install::merged(held, pp_and_qq_meshes());
    const std::filesystem::path qq    = colcon_install::sources(held, "qq");
    if(share.empty() || !colcon_install::link_file(qq / "meshes/b.stl", share / "pp/meshes/b.stl") || !colcon_install::link_file(qq / "urdf/x.xacro", share / "pp/urdf/x.xacro"))
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }

    CHECK(refuses(load_in(held, share, mesh_link("package://pp/meshes/b.stl")), meios::diagnostic_code::uncontained_asset));
    std::vector<xacro_probe::captured> records;
    meios::log_sink_f log{xacro_probe::recorder{records}};
    CHECK(refuses(load_in(held, share, include_tree::include("package://pp/urdf/x.xacro") + "<link name=\"${leaf}\"/>", log), meios::diagnostic_code::unresolved_include));
    CHECK(xacro_probe::coded(records, meios::diagnostic_code::uncontained_asset) == 1);
}
