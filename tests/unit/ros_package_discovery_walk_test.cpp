#include "xacro_include_tree.h"
#include "ros_package_fixture.h"

#include <meios/ros/ros_package_source.h>

#include <meios/io/resolved_asset.h>

#include <meios/diagnostic/log_sink.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <optional>
#include <filesystem>
#include <string_view>

// tmpfs lists the newest entry first, and a walk that drops a second spelling misses whichever it reaches second.
TEST_CASE("a package directory a ROS_PACKAGE_PATH entry reaches under two names, itself and a link to it, is listed under both when found by its manifest.xml, and once "
          "under its name element when found by its package.xml",
          "[ros][link][discovery]")
{
    for(const bool link_first : {false, true})
    {
        INFO("links made first: " << link_first);
        const include_tree::tree held;
        const std::filesystem::path ws = held.root() / "ws";
        auto link                      = [&ws] { return ros_test::linked_directory(ws / "rb", ws / "alias") && ros_test::linked_directory(ws / "cat", ws / "cat_alias"); };
        if(link_first && !link())
            SKIP("this host cannot create a symlink");
        held.write("ws/rb/manifest.xml", "<package><name>rb</name></package>");
        held.write("ws/rb/meshes/x.stl", "solid\n");
        held.write("ws/cat/package.xml", "<package><name>foo</name></package>");
        held.write("ws/cat/meshes/x.stl", "solid\n");
        if(!link_first && !link())
            SKIP("this host cannot create a symlink");
        meios::log_sink silent;
        meios::ros_package_source ros({ws}, {}, silent);

        CHECK(ros.packages() == std::vector<std::string>{"alias", "foo", "rb"});
        for(const std::string_view name : {"rb", "alias"})
            ros_test::require_authorized(ros.locate(name, ros_test::mesh), ws, ws / "rb");
        ros_test::require_authorized(ros.locate("foo", ros_test::mesh), ws, ws / "cat");
    }
}

TEST_CASE("a link inside a package directory is not followed, so the package it leads to is not listed through it", "[ros][link][discovery]")
{
    const include_tree::tree held;
    const std::filesystem::path ws = held.root() / "ws";
    held.write("ws/a/package.xml", "<package><name>a</name></package>");
    held.write("repos/c/manifest.xml", ros_test::rosbuild_manifest);
    if(!ros_test::linked_directory(held.root() / "repos" / "c", ws / "a" / "inner"))
        SKIP("this host cannot create a symlink");
    meios::log_sink silent;
    const meios::ros_package_source ros({ws}, {}, silent);

    CHECK(ros.packages() == std::vector<std::string>{"a"});
}

TEST_CASE("a link out of a ROS_PACKAGE_PATH entry to a directory of packages lists each package under it by its own name, and their files load", "[ros][link][discovery]")
{
    const include_tree::tree held;
    const std::filesystem::path outside = held.root() / "tree";
    held.write("tree/c/manifest.xml", ros_test::rosbuild_manifest);
    held.write("tree/c/meshes/x.stl", "solid\n");
    held.write("tree/d/package.xml", "<package><name>d</name></package>");
    held.write("tree/d/meshes/x.stl", "solid\n");
    if(!ros_test::linked_directory(outside, held.root() / "ws" / "ext"))
        SKIP("this host cannot create a symlink");
    meios::log_sink silent;
    meios::ros_package_source ros({held.root() / "ws"}, {}, silent);

    CHECK(ros.packages() == std::vector<std::string>{"c", "d"});
    for(const std::string_view name : {"c", "d"})
        ros_test::require_authorized(ros.locate(name, ros_test::mesh), outside / name, outside / name);
}

TEST_CASE("a link cycle among the plain directories under a ROS_PACKAGE_PATH entry ends the walk, and the package beside it is listed once", "[ros][link][discovery]")
{
    const include_tree::tree held;
    const std::filesystem::path ws = held.root() / "ws";
    held.write("ws/p/manifest.xml", ros_test::rosbuild_manifest);
    held.write("ws/p/meshes/x.stl", "solid\n");
    if(!ros_test::linked_directory(ws, ws / "sub" / "back"))
        SKIP("this host cannot create a symlink");
    meios::log_sink silent;
    meios::ros_package_source ros({ws}, {}, silent);

    CHECK(ros.packages() == std::vector<std::string>{"p"});
    ros_test::require_authorized(ros.locate("p", ros_test::mesh), ws, ws / "p");
}

TEST_CASE("two package directories under one ROS_PACKAGE_PATH entry with the same name list it once, served from one of the two", "[ros][discovery]")
{
    const include_tree::tree held;
    const std::filesystem::path ws = held.root() / "ws";
    const std::filesystem::path a  = ros_test::ros1_package(ws / "a" / "p", "p");
    const std::filesystem::path b  = ros_test::ros1_package(ws / "b" / "p", "p");
    meios::log_sink silent;
    meios::ros_package_source ros({ws}, {}, silent);

    CHECK(ros.packages() == std::vector<std::string>{"p"});
    const std::optional<meios::resolved_asset> hit = ros.locate("p", ros_test::mesh);
    REQUIRE(hit.has_value());
    CHECK((std::filesystem::equivalent(hit->path(), a / ros_test::mesh) || std::filesystem::equivalent(hit->path(), b / ros_test::mesh)));
}

TEST_CASE("of two ROS_PACKAGE_PATH entries holding the same package name, the first lists it, in either order", "[ros][discovery]")
{
    const include_tree::tree held;
    const std::filesystem::path ws1 = held.root() / "ws1";
    const std::filesystem::path ws2 = held.root() / "ws2";
    ros_test::ros1_package(ws1 / "p", "p");
    ros_test::ros1_package(ws2 / "p", "p");
    meios::log_sink silent;
    for(const std::vector<std::filesystem::path> &entries : {std::vector{ws1, ws2}, std::vector{ws2, ws1}})
    {
        meios::ros_package_source ros(entries, {}, silent);
        ros_test::require_authorized(ros.locate("p", ros_test::mesh), entries.front(), entries.front() / "p");
    }
}

TEST_CASE("an ament prefix's package wins over a ROS_PACKAGE_PATH entry's package of the same name, and of two prefixes the first wins, in either order", "[ros][discovery]")
{
    const include_tree::tree held;
    const std::filesystem::path pre1 = held.root() / "pre1";
    const std::filesystem::path pre2 = held.root() / "pre2";
    ros_test::ros1_package(held.root() / "ws" / "p", "p");
    const std::filesystem::path base1 = ros_test::ament_package(pre1, "p");
    const std::filesystem::path base2 = ros_test::ament_package(pre2, "p");
    meios::log_sink silent;
    for(const std::vector<std::filesystem::path> &prefixes : {std::vector{pre1, pre2}, std::vector{pre2, pre1}})
    {
        const std::filesystem::path base = prefixes.front() == pre1 ? base1 : base2;
        meios::ros_package_source ros({held.root() / "ws"}, prefixes, silent);
        ros_test::require_authorized(ros.locate("p", ros_test::mesh), base.parent_path(), base);
    }
}

TEST_CASE("a ROS1 walk lists a package under a hidden directory, under a rospack_nosubdirs directory and under an entry holding CATKIN_IGNORE, and a metapackage, and none "
          "under a CATKIN_IGNORE directory below the entry or nested in a package",
          "[ros][discovery]")
{
    const include_tree::tree held;
    const std::filesystem::path ws = held.root() / "ws";
    ros_test::ros1_package(ws / ".hidden" / "h", "h");
    held.write("ws/nosub/rospack_nosubdirs", "");
    ros_test::ros1_package(ws / "nosub" / "n", "n");
    held.write("ws/meta/package.xml", "<package><name>meta</name><export><metapackage/></export></package>");
    held.write("ws/ci/CATKIN_IGNORE", "");
    ros_test::ros1_package(ws / "ci" / "r", "r");
    ros_test::ros1_package(ws / "outer", "outer");
    ros_test::ros1_package(ws / "outer" / "inner", "inner");
    held.write("ign/CATKIN_IGNORE", "");
    ros_test::ros1_package(held.root() / "ign" / "g", "g");
    meios::log_sink silent;

    CHECK(meios::ros_package_source({ws}, {}, silent).packages() == std::vector<std::string>{"h", "meta", "n", "outer"});
    CHECK(meios::ros_package_source({held.root() / "ign"}, {}, silent).packages() == std::vector<std::string>{"g"});
}

TEST_CASE("a ROS_PACKAGE_PATH entry that is itself a package is listed, as are the packages below it, and so is a package under an AMENT_IGNORE directory", "[ros][discovery]")
{
    const include_tree::tree held;
    const std::filesystem::path self = held.root() / "self";
    const std::filesystem::path ws   = held.root() / "ws";
    ros_test::ros1_package(self, "self");
    ros_test::ros1_package(self / "test" / "nested", "nested");
    held.write("ws/ai/AMENT_IGNORE", "");
    ros_test::ros1_package(ws / "ai" / "q", "q");
    meios::log_sink silent;
    meios::ros_package_source ros({self}, {}, silent);

    CHECK(ros.packages() == std::vector<std::string>{"nested", "self"});
    ros_test::require_authorized(ros.locate("self", ros_test::mesh), self, self);
    CHECK(meios::ros_package_source({ws}, {}, silent).packages() == std::vector<std::string>{"q"});
}
