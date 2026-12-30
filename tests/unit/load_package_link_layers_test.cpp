#include "xacro_include_tree.h"
#include "colcon_install_tree.h"

#include <meios/urdf.h>

#include <meios/io/source_stack.h>
#include <meios/io/bundle_source.h>
#include <meios/io/resolved_asset.h>
#include <meios/io/directory_source.h>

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
#include <filesystem>
#include <string_view>

namespace
{

using load_outcome = meios::expected<meios::load_result, meios::load_error>;

colcon_install::packages pp_mesh()
{
    return {{"pp", {{"meshes/a.stl", "solid a\nendsolid a\n"}}}};
}

// Empty where this host cannot make a link.
std::filesystem::path installed_with_own_file(const include_tree::tree &held)
{
    const std::filesystem::path share = colcon_install::merged(held, pp_mesh());
    if(!share.empty())
        held.write("install/share/pp/meshes/own.stl", "solid o\nendsolid o\n");
    return share;
}

// Empty where this host cannot make a link.
std::filesystem::path linked_out_of_package(const include_tree::tree &held)
{
    const std::filesystem::path share = colcon_install::merged(held, {{"pp", {{"meshes/a.stl", "solid a\nendsolid a\n"}}}, {"qq", {{"meshes/b.stl", "solid b\nendsolid b\n"}}}});
    if(share.empty() || !colcon_install::link_file(colcon_install::sources(held, "qq") / "meshes/b.stl", share / "pp/meshes/b.stl"))
        return {};
    return colcon_install::link_file(held.write("loose/c.stl", "solid c\nendsolid c\n"), share / "pp/meshes/c.stl") ? share : std::filesystem::path{};
}

bool shadow_noted(const meios::capturing_log_sink &log, std::string_view note)
{
    for(const meios::captured_diagnostic &record : log.records())
        if(record.message.find(note) != std::string::npos)
            return true;
    return false;
}

std::string mesh_link(std::string_view filename)
{
    return "<link name=\"base\"><visual><geometry><mesh filename=\"" + std::string(filename) + "\"/></geometry></visual></link>";
}

load_outcome load_from_bundle(const include_tree::tree &held, const std::filesystem::path &bundle, std::string_view filename)
{
    meios::log_sink silent;
    meios::capturing_log_sink log{silent};
    meios::source_stack sources{meios::bundle_source{bundle, log}};
    return meios::load_urdf(held.write("doc/robot.xacro", include_tree::robot(mesh_link(filename))), meios::urdf_load_options{}, sources, log);
}

std::optional<std::filesystem::path> resolved_mesh(const load_outcome &loaded)
{
    if(!loaded)
    {
        UNSCOPED_INFO(static_cast<std::int32_t>(loaded.error().code) << ": " << loaded.error().message);
        return std::nullopt;
    }
    if(loaded->robot.links.size() != 1 || loaded->robot.links.front().visuals.size() != 1)
        return std::nullopt;
    const auto *mesh = std::get_if<meios::mesh<>>(&loaded->robot.links.front().visuals.front().geom.shape);
    return mesh != nullptr ? mesh->resolved_path : std::nullopt;
}

}

TEST_CASE("a bundle refuses its file linked into the package's own sources, which a directory layer over the same tree reads", "[io][sources][bundle][link]")
{
    const include_tree::tree held;
    const std::filesystem::path share = colcon_install::merged(held, pp_mesh());
    if(share.empty())
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }

    std::vector<xacro_probe::captured> records;
    meios::log_sink_f log{xacro_probe::recorder{records}};
    meios::bundle_source bundle{share, log};
    meios::directory_source directory{share, log};
    CHECK_FALSE(bundle.locate("pp", "meshes/a.stl").has_value());
    CHECK(xacro_probe::coded(records, meios::diagnostic_code::uncontained_asset) == 1);
    const std::optional<meios::resolved_asset> read = directory.locate("pp", "meshes/a.stl");
    REQUIRE(read.has_value());
    CHECK(std::filesystem::equivalent(read->path(), colcon_install::sources(held, "pp") / "meshes/a.stl"));
}

TEST_CASE("a package mesh linked out of the only bundle fails the load as uncontained, while a file the bundle holds itself resolves", "[urdf][load][mesh][bundle][link]")
{
    const include_tree::tree held;
    const std::filesystem::path share = installed_with_own_file(held);
    if(share.empty())
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }

    const load_outcome linked = load_from_bundle(held, share, "package://pp/meshes/a.stl");
    CHECK_FALSE(resolved_mesh(linked).has_value());
    REQUIRE_FALSE(linked.has_value());
    CHECK(linked.error().code == meios::diagnostic_code::uncontained_asset);
    const std::optional<std::filesystem::path> own = resolved_mesh(load_from_bundle(held, share, "package://pp/meshes/own.stl"));
    REQUIRE(own.has_value());
    CHECK(std::filesystem::equivalent(*own, share / "pp/meshes/own.stl"));
}

TEST_CASE("a bundle says it does not hold a file linked out of its root and names no path for it", "[io][sources][bundle][link]")
{
    const include_tree::tree held;
    const std::filesystem::path share = installed_with_own_file(held);
    if(share.empty())
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }

    meios::log_sink silent;
    meios::bundle_source bundle{share, silent};
    CHECK_FALSE(bundle.answers("pp", "meshes/a.stl"));
    CHECK_FALSE(bundle.path_of("pp", "meshes/a.stl").has_value());
    CHECK(bundle.answers("pp", "meshes/own.stl"));
    CHECK(bundle.path_of("pp", "meshes/own.stl").has_value());
}

TEST_CASE("a directory layer says it holds a symlink-installed file and names it where its lookup reads it, and says no for a link out of every package's sources",
          "[io][sources][directory][link]")
{
    const include_tree::tree held;
    const std::filesystem::path share = linked_out_of_package(held);
    if(share.empty())
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }

    meios::log_sink silent;
    meios::directory_source directory{share, silent};
    const std::optional<meios::resolved_asset> read  = directory.locate("pp", "meshes/a.stl");
    const std::optional<std::filesystem::path> named = directory.path_of("pp", "meshes/a.stl");
    REQUIRE((read.has_value() && named.has_value()));
    CHECK(directory.answers("pp", "meshes/a.stl"));
    CHECK(std::filesystem::equivalent(*named, read->path()));
    CHECK(directory.answers("pp", "meshes/b.stl"));
    CHECK(directory.path_of("pp", "meshes/b.stl").has_value());
    CHECK_FALSE(directory.answers("pp", "meshes/c.stl"));
    CHECK_FALSE(directory.path_of("pp", "meshes/c.stl").has_value());
    CHECK_FALSE(directory.locate("pp", "meshes/c.stl").has_value());
}

TEST_CASE("a lower directory layer holding the same symlink-installed file is named in the shadow note", "[io][sources][stack][link]")
{
    const include_tree::tree held;
    const std::filesystem::path share = colcon_install::merged(held, pp_mesh());
    if(share.empty())
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }

    meios::log_sink silent;
    meios::capturing_log_sink log{silent};
    meios::source_stack sources{meios::directory_source{share, log}, meios::directory_source{share, log}};
    REQUIRE(sources.locate("pp", "meshes/a.stl", log).has_value());
    CHECK(shadow_noted(log, "\"pp/meshes/a.stl\" also resolved by lower-precedence layer 1"));
}
