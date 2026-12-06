#include "xacro_include_tree.h"
#include "colcon_install_tree.h"

#include <meios/urdf.h>

#include <meios/io/source_stack.h>
#include <meios/io/bundle_source.h>
#include <meios/io/directory_source.h>

#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/diagnostic_code.h>
#include <meios/diagnostic/capturing_log_sink.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <cstdint>
#include <variant>
#include <optional>
#include <filesystem>
#include <string_view>
#include <system_error>

namespace
{

using load_outcome = meios::expected<meios::load_result, meios::load_error>;

const std::string solid = "solid a\nendsolid a\n";

std::string mesh_link(std::string_view filename)
{
    return "<link name=\"base\"><visual><geometry><mesh filename=\"" + std::string(filename) + "\"/></geometry></visual></link>";
}

template<typename Layer>
load_outcome load_through(const include_tree::tree &held, const std::filesystem::path &root, std::string_view filename)
{
    meios::log_sink silent;
    meios::capturing_log_sink log{silent};
    meios::source_stack sources{Layer{root, log}};
    return meios::load(held.write("doc/robot.xacro", include_tree::robot(mesh_link(filename))), meios::load_options{}, sources, log);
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

bool resolves_to(const load_outcome &loaded, const std::filesystem::path &expected)
{
    const std::optional<std::filesystem::path> mesh = resolved_mesh(loaded);
    std::error_code error;
    return mesh.has_value() && std::filesystem::equivalent(*mesh, expected, error);
}

enum class admitting
{
    unchecked,
    document_and_roots,
    with_layers,
};

bool lists(const std::string &message, admitting listed)
{
    if(listed == admitting::unchecked)
        return true;
    const bool layers = message.find("each package directory a source layer holds, and anywhere under each directory a source layer") != std::string::npos;
    return message.find("lands outside every directory that admits it") != std::string::npos && message.find("each configured package root") != std::string::npos &&
            layers == (listed == admitting::with_layers);
}

bool refused_uncontained(const load_outcome &loaded, admitting listed)
{
    if(loaded)
        return false;
    UNSCOPED_INFO(loaded.error().message);
    return loaded.error().code == meios::diagnostic_code::uncontained_asset && lists(loaded.error().message, listed);
}

std::filesystem::path workspace(const include_tree::tree &held)
{
    held.write("ws/p/meshes/a.stl", solid);
    held.write("ws/sub/m.stl", solid);
    held.write("outside.stl", solid);
    return held.root() / "ws";
}

}

TEST_CASE("a find-led mesh through a directory layer with no package root resolves the layer's file, as does an absolute mesh anywhere under its root", "[urdf][load][mesh][layer]")
{
    const include_tree::tree held;
    const std::filesystem::path ws = workspace(held);

    CHECK(resolves_to(load_through<meios::directory_source>(held, ws, "$(find p)/meshes/a.stl"), ws / "p/meshes/a.stl"));
    CHECK(resolves_to(load_through<meios::directory_source>(held, ws, (ws / "sub/m.stl").generic_string()), ws / "sub/m.stl"));
}

TEST_CASE("a mesh above a directory layer's root, linked out of it, or reached by a relative climb refuses as uncontained with no package root", "[urdf][load][mesh][layer][link]")
{
    const include_tree::tree held;
    const std::filesystem::path ws = workspace(held);

    CHECK(refused_uncontained(load_through<meios::directory_source>(held, ws, (held.root() / "outside.stl").generic_string()), admitting::with_layers));
    CHECK(refused_uncontained(load_through<meios::directory_source>(held, ws, "../ws/p/meshes/a.stl"), admitting::document_and_roots));
    if(!colcon_install::link_file(held.write("elsewhere/z.stl", solid), ws / "sub/linked.stl"))
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }
    CHECK(refused_uncontained(load_through<meios::directory_source>(held, ws, (ws / "sub/linked.stl").generic_string()), admitting::with_layers));
}

TEST_CASE("a find-led mesh of a symlink install a directory layer answers resolves with no package root to the file its package reference resolves to",
          "[urdf][load][mesh][layer][link]")
{
    const include_tree::tree held;
    const std::filesystem::path share = colcon_install::merged(held, {{"pp", {{"meshes/a.stl", solid}}}});
    if(share.empty())
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }

    const std::optional<std::filesystem::path> by_package = resolved_mesh(load_through<meios::directory_source>(held, share, "package://pp/meshes/a.stl"));
    REQUIRE(by_package.has_value());
    CHECK(resolves_to(load_through<meios::directory_source>(held, share, "$(find pp)/meshes/a.stl"), *by_package));
    CHECK(std::filesystem::equivalent(*by_package, colcon_install::sources(held, "pp") / "meshes/a.stl"));
}

TEST_CASE("a find-led mesh of a symlink install a bundle answers refuses as uncontained, as its package reference does", "[urdf][load][mesh][bundle][link]")
{
    const include_tree::tree held;
    const std::filesystem::path share = colcon_install::merged(held, {{"pp", {{"meshes/a.stl", solid}}}});
    if(share.empty())
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }

    CHECK(refused_uncontained(load_through<meios::bundle_source>(held, share, "package://pp/meshes/a.stl"), admitting::unchecked));
    CHECK(refused_uncontained(load_through<meios::bundle_source>(held, share, "$(find pp)/meshes/a.stl"), admitting::with_layers));
}
