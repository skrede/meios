#include "xacro_include_tree.h"
#include "colcon_install_tree.h"

#include <meios/urdf.h>

#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/diagnostic_code.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <cstdint>
#include <filesystem>
#include <string_view>
#include <initializer_list>

namespace
{

using load_outcome = meios::expected<meios::load_result, meios::load_error>;

// Returns the configured root, or an empty path where this host cannot make a link.
std::filesystem::path package_linked_away(const include_tree::tree &held)
{
    held.write("ws/pp/package.xml", colcon_install::manifest("pp"));
    held.write("ws/pp/c.xacro", include_tree::binds("pp_c"));
    held.write("elsewhere/inner/kept.xacro", include_tree::robot(""));
    const std::filesystem::path ws = held.root() / "ws";
    return colcon_install::link_directory(held.root() / "elsewhere/inner", ws / "pp/linkdir") ? ws : std::filesystem::path{};
}

load_outcome load_including(const include_tree::tree &held, const std::filesystem::path &ws, std::string_view filename)
{
    meios::load_options opts;
    opts.package_roots = {ws};
    meios::log_sink silent;
    const std::string body = include_tree::include(filename) + "<link name=\"${leaf}\"/>";
    return meios::load(held.write("doc/robot.xacro", include_tree::robot(body)), opts, silent);
}

load_outcome load_parent_after_link(const include_tree::tree &held, const std::filesystem::path &ws)
{
    return load_including(held, ws, "package://pp/linkdir/../c.xacro");
}

bool loads_leaf(const load_outcome &loaded, std::string_view leaf)
{
    if(!loaded)
        UNSCOPED_INFO(static_cast<std::int32_t>(loaded.error().code) << ": " << loaded.error().message);
    return loaded && loaded->robot.links.size() == 1 && loaded->robot.links.front().name == leaf;
}

bool refuses(const load_outcome &loaded, meios::diagnostic_code code)
{
    if(loaded)
        return false;
    UNSCOPED_INFO(static_cast<std::int32_t>(loaded.error().code) << ": " << loaded.error().message);
    return loaded.error().code == code;
}

bool mentions(const load_outcome &loaded, std::string_view text)
{
    return !loaded && loaded.error().message.find(text) != std::string::npos;
}

constexpr std::string_view link_clause = "was taken at the link's target";

}

TEST_CASE("a package include whose parent step follows a link to a directory lacking the file refuses on POSIX rather than reading the package's own file",
          "[urdf][load][include][link]")
{
    const include_tree::tree held;
    const std::filesystem::path ws = package_linked_away(held);
    if(ws.empty())
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }

    const load_outcome loaded = load_parent_after_link(held, ws);
    if constexpr(include_tree::reduces_parent_lexically)
        CHECK(loads_leaf(loaded, "pp_c"));
    else
    {
        CHECK(refuses(loaded, meios::diagnostic_code::unresolved_include));
        for(std::string_view named : std::initializer_list<std::string_view>{"\"package://pp/linkdir/../c.xacro\"", "\"pp/linkdir\"", "\"c.xacro\"", link_clause})
        {
            INFO(named);
            CHECK(mentions(loaded, named));
        }
        CHECK_FALSE(mentions(loaded, "\"pp/c.xacro\""));
        CHECK_FALSE(mentions(loaded, "elsewhere"));
    }
}

TEST_CASE("a package include finding nothing is named as written where its spelling holds a parent step, and by its package and path where it holds none", "[urdf][load][include]")
{
    const include_tree::tree held;
    held.write("ws/pp/package.xml", colcon_install::manifest("pp"));
    held.write("ws/pp/sub/kept.xacro", include_tree::robot(""));
    const std::filesystem::path ws = held.root() / "ws";

    const load_outcome stepped = load_including(held, ws, "package://pp/sub/../missing.xacro");
    CHECK(refuses(stepped, meios::diagnostic_code::unresolved_include));
    CHECK(mentions(stepped, "\"package://pp/sub/../missing.xacro\""));
    CHECK_FALSE(mentions(stepped, link_clause));

    const load_outcome plain = load_including(held, ws, "package://pp/missing.xacro");
    CHECK(refuses(plain, meios::diagnostic_code::unresolved_include));
    CHECK(mentions(plain, "\"pp/missing.xacro\""));
}

TEST_CASE("a package include whose parent step follows a link to a file outside the root refuses as uncontained on POSIX rather than reading the package's own file",
          "[urdf][load][include][link]")
{
    const include_tree::tree held;
    const std::filesystem::path ws = package_linked_away(held);
    if(ws.empty())
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }
    held.write("elsewhere/c.xacro", include_tree::binds("elsewhere_c"));

    const load_outcome loaded = load_parent_after_link(held, ws);
    if constexpr(include_tree::reduces_parent_lexically)
        CHECK(loads_leaf(loaded, "pp_c"));
    else
        CHECK(refuses(loaded, meios::diagnostic_code::uncontained_asset));
}
