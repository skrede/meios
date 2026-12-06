#include "xacro_include_tree.h"
#include "load_layer_followed_fixture.h"

#include <meios/diagnostic/diagnostic_code.h>

#include <catch2/catch_test_macros.hpp>

#include <filesystem>

namespace
{

using namespace layer_followed;

std::filesystem::path workspace(const include_tree::tree &held)
{
    held.write("ws/p/urdf/c.xacro", include_tree::binds("p_urdf_c"));
    held.write("ws/sub/deep.xacro", include_tree::binds("deep"));
    held.write("elsewhere/z.xacro", include_tree::binds("elsewhere"));
    return held.root() / "ws";
}

}

TEST_CASE("a link directly in a directory layer's root out of it is followed only when outside links are followed", "[xacro][include][layer][link]")
{
    const include_tree::tree held;
    const std::filesystem::path ws = workspace(held);
    if(!link_elsewhere(held, ws / "linked.xacro"))
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }
    require_followed_only_when_asked(reading(held, (ws / "linked.xacro").generic_string()), ws);
}

TEST_CASE("a link under a directory layer's subdirectory or its package directory, or reached by a find's climb, is followed only when outside links are followed",
          "[xacro][include][layer][link]")
{
    const include_tree::tree held;
    const std::filesystem::path ws = workspace(held);
    if(!link_elsewhere(held, ws / "sub" / "linked.xacro") || !link_elsewhere(held, ws / "p" / "urdf" / "linked.xacro") || !link_elsewhere(held, ws / "linked.xacro"))
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }
    require_followed_only_when_asked(reading(held, (ws / "sub" / "linked.xacro").generic_string()), ws);
    require_followed_only_when_asked(reading(held, (ws / "p" / "urdf" / "linked.xacro").generic_string()), ws);
    require_followed_only_when_asked(reading(held, "$(find p)/../linked.xacro"), ws);
}

TEST_CASE("a landing spelled outside every directory a directory layer admits refuses even when outside links are followed", "[xacro][include][layer][link]")
{
    const include_tree::tree held;
    const std::filesystem::path ws = workspace(held);
    require_refused(expand_following(reading(held, (held.root() / "elsewhere" / "z.xacro").generic_string()), ws, meios::link_policy::any), meios::diagnostic_code::uncontained_asset);
}

TEST_CASE("a landing spelled through an alias elsewhere of a directory layer's root or of a package directory it holds refuses even when outside links are followed",
          "[xacro][include][layer][link]")
{
    const include_tree::tree held;
    const std::filesystem::path ws = workspace(held);
    if(!link_elsewhere(held, ws / "linked.xacro") || !link_elsewhere(held, ws / "p" / "urdf" / "linked.xacro") || !alias_directory(ws, held.root() / "alias") ||
       !alias_directory(ws / "p", held.root() / "other" / "p"))
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }
    for(const std::filesystem::path &alias : {held.root() / "alias" / "linked.xacro", held.root() / "other" / "p" / "urdf" / "linked.xacro"})
        require_refused(expand_following(reading(held, alias.generic_string()), ws, meios::link_policy::any), meios::diagnostic_code::uncontained_asset);
    require_followed_only_when_asked(reading(held, (ws / "linked.xacro").generic_string()), ws);
    require_followed_only_when_asked(reading(held, (ws / "p" / "urdf" / "linked.xacro").generic_string()), ws);
}

TEST_CASE("a link in a directory layer whose root is given as a link is followed by the root's spelling or its target's only when outside links are followed",
          "[xacro][include][layer][link]")
{
    const include_tree::tree held;
    const std::filesystem::path ws   = workspace(held);
    const std::filesystem::path root = held.root() / "wslink";
    if(!link_elsewhere(held, ws / "linked.xacro") || !alias_directory(ws, root))
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }
    require_followed_only_when_asked(reading(held, (root / "linked.xacro").generic_string()), root);
    require_followed_only_when_asked(reading(held, (ws / "linked.xacro").generic_string()), root);
}
