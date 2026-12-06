#include "xacro_include_tree.h"

#include <meios/ros/ros_package_source.h>

#include <meios/xacro.h>

#include <meios/io/source_stack.h>

#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/diagnostic_code.h>

#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <string_view>
#include <system_error>

namespace
{

using include_tree::expansion_result;

expansion_result expand_from(const include_tree::tree &held, const std::filesystem::path &entry, std::string_view filename)
{
    meios::log_sink_f log{[](auto &&...) {}};
    meios::source_stack sources{meios::ros_package_source({entry}, {}, log)};
    return include_tree::expand_text(include_tree::reads_leaf(filename), held.root() / "doc" / "robot.xacro", sources, log);
}

bool linked_directory(const std::filesystem::path &target, const std::filesystem::path &link)
{
    std::error_code error;
    std::filesystem::create_directories(link.parent_path(), error);
    std::filesystem::create_directory_symlink(target, link, error);
    return !error;
}

bool renders(const expansion_result &out, std::string_view name)
{
    if(!out)
        UNSCOPED_INFO(meios::to_string(out.error().code) << ": " << out.error().message);
    return include_tree::renders_link(out, name);
}

bool refuses_uncontained(const expansion_result &out)
{
    if(out)
        return false;
    UNSCOPED_INFO(meios::to_string(out.error().code) << ": " << out.error().message);
    return out.error().code == meios::diagnostic_code::uncontained_asset;
}

}

TEST_CASE("a ROS_PACKAGE_PATH entry given as a link admits a file anywhere under its target by either spelling", "[ros][include][link][layer]")
{
    const include_tree::tree held;
    held.write("ws/p/package.xml", "<package><name>p</name></package>");
    held.write("ws/loose.xacro", include_tree::binds("loose"));
    held.write("ws/sub/deep.xacro", include_tree::binds("deep"));
    const std::filesystem::path link = held.root() / "wslink";
    if(!linked_directory(held.root() / "ws", link))
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }
    CHECK(renders(expand_from(held, link, (link / "loose.xacro").generic_string()), "loose"));
    CHECK(renders(expand_from(held, link, (held.root() / "ws" / "loose.xacro").generic_string()), "loose"));
    CHECK(renders(expand_from(held, link, (held.root() / "ws" / "sub" / "deep.xacro").generic_string()), "deep"));
}

TEST_CASE("a directory a package directory was found in that is a link admits a file anywhere under its target, and one beside that target refuses", "[ros][include][link][layer]")
{
    const include_tree::tree held;
    held.write("x/group/pkg/package.xml", "<package><name>pkg</name></package>");
    held.write("x/group/loose.xacro", include_tree::binds("group_loose"));
    held.write("x/group/sub/deep.xacro", include_tree::binds("deep"));
    const std::filesystem::path secret = held.write("x/secret.xacro", include_tree::binds("secret"));
    const std::filesystem::path ws     = held.root() / "ws";
    if(!linked_directory(held.root() / "x" / "group", ws / "src" / "group"))
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }
    CHECK(renders(expand_from(held, ws, (ws / "src" / "group" / "loose.xacro").generic_string()), "group_loose"));
    CHECK(renders(expand_from(held, ws, (held.root() / "x" / "group" / "loose.xacro").generic_string()), "group_loose"));
    CHECK(renders(expand_from(held, ws, (held.root() / "x" / "group" / "sub" / "deep.xacro").generic_string()), "deep"));
    CHECK(refuses_uncontained(expand_from(held, ws, secret.generic_string())));
}

TEST_CASE("a linked directory between a ROS_PACKAGE_PATH entry and the directory a package directory was found in admits a file under its target, "
          "and one beside that target refuses",
          "[ros][include][link][layer]")
{
    const include_tree::tree held;
    held.write("z/src/group/pkg/package.xml", "<package><name>pkg</name></package>");
    held.write("z/src/loose.xacro", include_tree::binds("src_loose"));
    const std::filesystem::path secret = held.write("z/secret.xacro", include_tree::binds("secret"));
    const std::filesystem::path ws     = held.root() / "ws";
    if(!linked_directory(held.root() / "z" / "src", ws / "src"))
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }
    CHECK(renders(expand_from(held, ws, (ws / "src" / "loose.xacro").generic_string()), "src_loose"));
    CHECK(renders(expand_from(held, ws, (held.root() / "z" / "src" / "loose.xacro").generic_string()), "src_loose"));
    CHECK(renders(expand_from(held, ws, "$(find pkg)/../../loose.xacro"), "src_loose"));
    CHECK(refuses_uncontained(expand_from(held, ws, secret.generic_string())));
}

TEST_CASE("a link under a ROS_PACKAGE_PATH entry on no path to a package directory admits nothing at its target", "[ros][include][link][layer]")
{
    const include_tree::tree held;
    held.write("ws/src/group/pkg/package.xml", "<package><name>pkg</name></package>");
    const std::filesystem::path target = held.write("elsewhere/x.xacro", include_tree::binds("elsewhere_x"));
    const std::filesystem::path ws     = held.root() / "ws";
    if(!linked_directory(held.root() / "elsewhere", ws / "stray"))
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }
    CHECK(refuses_uncontained(expand_from(held, ws, (ws / "stray" / "x.xacro").generic_string())));
    CHECK(refuses_uncontained(expand_from(held, ws, target.generic_string())));
}
