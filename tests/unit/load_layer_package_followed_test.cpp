#include "xacro_include_tree.h"

#include <meios/xacro.h>

#include <meios/io/source_stack.h>
#include <meios/io/directory_source.h>

#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/diagnostic_code.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <filesystem>
#include <system_error>

namespace
{

using include_tree::expansion_result;

expansion_result expand_with(const std::filesystem::path &document, meios::source_stack &sources, bool follow, const std::vector<std::filesystem::path> &roots)
{
    meios::log_sink_f log{[](auto &&...) {}};
    meios::include_options includes;
    includes.follow_outside_links = follow;
    meios::eval_scope scope;
    return meios::expand(include_tree::read_file(document), scope, sources, document, meios::expansion_limits{}, meios::eval_policy::fail, {}, log, includes, roots);
}

expansion_result expand_following(const std::filesystem::path &document, const std::filesystem::path &layer, bool follow)
{
    meios::log_sink_f log{[](auto &&...) {}};
    meios::source_stack sources;
    sources.push_back(meios::source_handle(meios::directory_source{layer, log}));
    return expand_with(document, sources, follow, {});
}

expansion_result expand_rooted(const std::filesystem::path &document, const std::filesystem::path &root, bool follow)
{
    meios::source_stack sources;
    return expand_with(document, sources, follow, {root});
}

std::filesystem::path workspace(const include_tree::tree &held)
{
    held.write("ws/p/urdf/c.xacro", include_tree::binds("p_urdf_c"));
    held.write("ws/sub/deep.xacro", include_tree::binds("deep"));
    held.write("elsewhere/z.xacro", include_tree::binds("elsewhere"));
    return held.root() / "ws";
}

std::filesystem::path reading(const include_tree::tree &held, const std::string &filename)
{
    return held.write("doc/top.xacro", include_tree::reads_leaf(filename));
}

bool link_elsewhere(const include_tree::tree &held, const std::filesystem::path &link)
{
    return include_tree::linked(held.root() / "elsewhere" / "z.xacro", link);
}

void require_refused(const expansion_result &out, meios::diagnostic_code code)
{
    REQUIRE_FALSE(out.has_value());
    INFO(out.error().message);
    CHECK(out.error().code == code);
}

bool alias_directory(const std::filesystem::path &target, const std::filesystem::path &link)
{
    std::error_code error;
    std::filesystem::create_directories(link.parent_path(), error);
    std::filesystem::create_directory_symlink(target, link, error);
    return !error;
}

// The root names `<t>/b/ws` where the platform resolves it, while its lexical form names `<t>/a/ws`.
std::filesystem::path through_parent_step(const include_tree::tree &held)
{
    held.write("b/ws/p/urdf/c.xacro", include_tree::binds("p_urdf_c"));
    held.write("a/ws/secret.xacro", include_tree::binds("secret"));
    held.write("elsewhere/z.xacro", include_tree::binds("elsewhere"));
    std::filesystem::create_directories(held.root() / "b" / "c");
    if(!alias_directory(held.root() / "b" / "c", held.root() / "a" / "link") || !link_elsewhere(held, held.root() / "b" / "ws" / "linked.xacro"))
        return {};
    return held.root() / "a" / "link" / ".." / "ws";
}

void require_followed_only_when_asked(const std::filesystem::path &top, const std::filesystem::path &ws)
{
    require_refused(expand_following(top, ws, false), meios::diagnostic_code::uncontained_asset);
    CHECK(include_tree::renders_link(expand_following(top, ws, true), "elsewhere"));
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
    require_refused(expand_following(reading(held, (held.root() / "elsewhere" / "z.xacro").generic_string()), ws, true), meios::diagnostic_code::uncontained_asset);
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
        require_refused(expand_following(reading(held, alias.generic_string()), ws, true), meios::diagnostic_code::uncontained_asset);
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

TEST_CASE("a plain file under the lexical form of a directory layer or package root spelled through a link's parent step refuses even when outside links are followed",
          "[xacro][include][layer][link]")
{
    const include_tree::tree held;
    const std::filesystem::path root = through_parent_step(held);
    if(root.empty())
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }
    const std::filesystem::path top = reading(held, (held.root() / "a" / "ws" / "secret.xacro").generic_string());
    for(const bool follow : {false, true})
    {
        INFO("outside links followed: " << follow);
        require_refused(expand_following(top, root, follow), meios::diagnostic_code::uncontained_asset);
        require_refused(expand_rooted(top, root, follow), meios::diagnostic_code::uncontained_asset);
    }
}

TEST_CASE("a link inside the target of a directory layer or package root spelled through a link's parent step is followed only when outside links are followed",
          "[xacro][include][layer][link]")
{
    const include_tree::tree held;
    const std::filesystem::path root = through_parent_step(held);
    if(root.empty())
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }
    const std::filesystem::path top = reading(held, (held.root() / "b" / "ws" / "linked.xacro").generic_string());
    require_followed_only_when_asked(top, root);
    require_refused(expand_rooted(top, root, false), meios::diagnostic_code::uncontained_asset);
    CHECK(include_tree::renders_link(expand_rooted(top, root, true), "elsewhere"));
    require_refused(expand_following(reading(held, "$(find p)/../linked.xacro"), root, true), meios::diagnostic_code::uncontained_asset);
}
