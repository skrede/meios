#include "xacro_include_tree.h"

#include <meios/ros/ros_package_source.h>

#include <meios/xacro.h>

#include <meios/io/source_stack.h>

#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/diagnostic_code.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <filesystem>
#include <string_view>

namespace
{

using include_tree::expansion_result;

using paths = std::vector<std::filesystem::path>;

expansion_result expand_through(const include_tree::tree &held, const paths &ros1_roots, const paths &ament_prefixes, std::string_view filename,
                                const meios::include_options &includes = meios::include_options())
{
    meios::log_sink_f log{[](auto &&...) {}};
    meios::source_stack sources{meios::ros_package_source(ros1_roots, ament_prefixes, log)};
    meios::eval_scope scope;
    const std::filesystem::path document = held.root() / "doc" / "robot.xacro";
    return meios::expand(include_tree::reads_leaf(filename), scope, sources, document, meios::expansion_limits{}, meios::eval_policy::fail, {}, log, includes);
}

std::filesystem::path ros1_workspace(const include_tree::tree &held)
{
    held.write("ws/p/package.xml", "<package><name>p</name></package>");
    held.write("ws/loose.xacro", include_tree::binds("loose"));
    held.write("outside.xacro", include_tree::binds("outside"));
    return held.root() / "ws";
}

std::filesystem::path ament_prefix(const include_tree::tree &held)
{
    held.write("pre/share/ament_index/resource_index/packages/p", "");
    held.write("pre/share/p/package.xml", "<package><name>p</name></package>");
    held.write("pre/share/loose.xacro", include_tree::binds("share_loose"));
    held.write("pre/share/other/x.xacro", include_tree::binds("other_x"));
    held.write("pre/loose.xacro", include_tree::binds("prefix_loose"));
    return held.root() / "pre";
}

bool renders(const expansion_result &out, std::string_view name)
{
    if(!out)
        UNSCOPED_INFO(meios::to_string(out.error().code) << ": " << out.error().message);
    return include_tree::renders_link(out, name);
}

bool refuses(const expansion_result &out, meios::diagnostic_code code)
{
    if(out)
        return false;
    UNSCOPED_INFO(meios::to_string(out.error().code) << ": " << out.error().message);
    return out.error().code == code;
}

}

TEST_CASE("a file directly in a ROS_PACKAGE_PATH entry holding its packages reads by an absolute or a find-led include, and one above the entry refuses", "[ros][include][layer]")
{
    const include_tree::tree held;
    const std::filesystem::path ws = ros1_workspace(held);

    CHECK(renders(expand_through(held, {ws}, {}, (ws / "loose.xacro").generic_string()), "loose"));
    CHECK(renders(expand_through(held, {ws}, {}, "$(find p)/../loose.xacro"), "loose"));
    CHECK(refuses(expand_through(held, {ws}, {}, "$(find p)/../../outside.xacro"), meios::diagnostic_code::uncontained_asset));
}

TEST_CASE("a file directly in a ROS_PACKAGE_PATH entry or in the directory a nested package lies in under it reads, and a link out of either refuses", "[ros][include][layer]")
{
    const include_tree::tree held;
    held.write("ws/src/group/pkg/package.xml", "<package><name>pkg</name></package>");
    const std::filesystem::path beside = held.write("ws/src/group/loose.xacro", include_tree::binds("group_loose"));
    const std::filesystem::path top    = held.write("ws/top.xacro", include_tree::binds("top"));
    const std::filesystem::path ws     = held.root() / "ws";

    CHECK(renders(expand_through(held, {ws}, {}, top.generic_string()), "top"));
    CHECK(renders(expand_through(held, {ws}, {}, "$(find pkg)/../../../top.xacro"), "top"));
    CHECK(renders(expand_through(held, {ws}, {}, beside.generic_string()), "group_loose"));
    CHECK(renders(expand_through(held, {ws}, {}, "$(find pkg)/../loose.xacro"), "group_loose"));
    const std::filesystem::path linked = beside.parent_path() / "linked.xacro";
    if(!include_tree::linked(held.write("elsewhere/z.xacro", include_tree::binds("elsewhere")), linked))
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }
    CHECK(refuses(expand_through(held, {ws}, {}, linked.generic_string()), meios::diagnostic_code::uncontained_asset));
    CHECK(refuses(expand_through(held, {ws}, {}, "$(find pkg)/../linked.xacro"), meios::diagnostic_code::uncontained_asset));
}

TEST_CASE("a file anywhere under a ROS_PACKAGE_PATH entry reads, in a directory no package directory lies directly in included", "[ros][include][layer]")
{
    const include_tree::tree held;
    held.write("ws/src/group/pkg/package.xml", "<package><name>pkg</name></package>");
    const std::filesystem::path loose = held.write("ws/src/loose.xacro", include_tree::binds("src_loose"));
    const std::filesystem::path ws    = held.root() / "ws";

    CHECK(renders(expand_through(held, {ws}, {}, loose.generic_string()), "src_loose"));
    CHECK(renders(expand_through(held, {ws}, {}, "$(find pkg)/../../loose.xacro"), "src_loose"));
}

TEST_CASE("a file directly in an ament prefix's share directory reads by an absolute or a find-led include", "[ros][include][layer]")
{
    const include_tree::tree held;
    const std::filesystem::path prefix = ament_prefix(held);

    CHECK(renders(expand_through(held, {}, {prefix}, (prefix / "share" / "loose.xacro").generic_string()), "share_loose"));
    CHECK(renders(expand_through(held, {}, {prefix}, "$(find p)/../loose.xacro"), "share_loose"));
}

TEST_CASE("a file anywhere under an ament prefix's share directory reads by an absolute or a find-led include", "[ros][include][layer]")
{
    const include_tree::tree held;
    const std::filesystem::path prefix = ament_prefix(held);

    CHECK(renders(expand_through(held, {}, {prefix}, (prefix / "share" / "other" / "x.xacro").generic_string()), "other_x"));
    CHECK(renders(expand_through(held, {}, {prefix}, "$(find p)/../other/x.xacro"), "other_x"));
}

TEST_CASE("a landing in an ament prefix outside its share directory refuses as uncontained", "[ros][include][layer]")
{
    const include_tree::tree held;
    const std::filesystem::path prefix = ament_prefix(held);

    CHECK(refuses(expand_through(held, {}, {prefix}, (prefix / "loose.xacro").generic_string()), meios::diagnostic_code::uncontained_asset));
    CHECK(refuses(expand_through(held, {}, {prefix}, "$(find p)/../../loose.xacro"), meios::diagnostic_code::uncontained_asset));
}

TEST_CASE("a link directly in an ament prefix's share directory out of it refuses, and a missing directory before a parent step there refuses on POSIX", "[ros][include][layer]")
{
    const include_tree::tree held;
    const std::filesystem::path share = ament_prefix(held) / "share";
    const expansion_result folded     = expand_through(held, {}, {share.parent_path()}, (share / "nonexist" / ".." / "loose.xacro").generic_string());
    if constexpr(include_tree::reduces_parent_lexically)
        CHECK(renders(folded, "share_loose"));
    else
        CHECK(refuses(folded, meios::diagnostic_code::unresolved_include));
    if(!include_tree::linked(held.write("elsewhere/z.xacro", include_tree::binds("elsewhere")), share / "linked.xacro"))
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }
    CHECK(refuses(expand_through(held, {}, {share.parent_path()}, (share / "linked.xacro").generic_string()), meios::diagnostic_code::uncontained_asset));
}

TEST_CASE("a link directly in an ament prefix's share directory out of it is followed only when outside links are followed", "[ros][include][layer][link]")
{
    const include_tree::tree held;
    const std::filesystem::path share = ament_prefix(held) / "share";
    if(!include_tree::linked(held.write("elsewhere/z.xacro", include_tree::binds("elsewhere")), share / "linked.xacro"))
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }
    meios::include_options following;
    following.outside_links  = meios::link_policy::any;
    const std::string linked = (share / "linked.xacro").generic_string();
    CHECK(refuses(expand_through(held, {}, {share.parent_path()}, linked), meios::diagnostic_code::uncontained_asset));
    CHECK(renders(expand_through(held, {}, {share.parent_path()}, linked, following), "elsewhere"));
}
