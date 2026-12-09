#include "xacro_include_tree.h"
#include "ros_package_fixture.h"

#include <meios/ros/ros_package_source.h>

#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/capturing_log_sink.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <cstdlib>
#include <fstream>
#include <algorithm>
#include <filesystem>
#include <string_view>

namespace
{

std::size_t warned(const meios::capturing_log_sink &log, std::string_view text)
{
    const std::vector<meios::captured_diagnostic> records = log.records();
    return static_cast<std::size_t>(std::ranges::count_if(records, [text](const meios::captured_diagnostic &record) { return record.message.find(text) != std::string::npos; }));
}

std::string quoted(const std::filesystem::path &path)
{
    return "\"" + path.string() + "\"";
}

}

TEST_CASE("a package found by its package.xml is named after the name element it holds, whether or not that matches its directory", "[ros][discovery]")
{
    const include_tree::tree held;
    held.write("ws/p/package.xml", "<package><name>p</name></package>");
    held.write("ws/repo/package.xml", "<package><name>foo</name></package>");
    meios::log_sink silent;
    const meios::ros_package_source ros({held.root() / "ws"}, {}, silent);

    CHECK(ros.packages() == std::vector<std::string>{"foo", "p"});
}

TEST_CASE("a package directory holding a package.xml and a manifest.xml is named after the package.xml's name element, not after its directory", "[ros][discovery]")
{
    const include_tree::tree held;
    const std::filesystem::path ws = held.root() / "ws";
    held.write("ws/repo/package.xml", "<package><name>catkin_rb</name></package>");
    held.write("ws/repo/manifest.xml", ros_test::rosbuild_manifest);
    held.write("ws/repo/meshes/x.stl", "solid\n");
    meios::log_sink silent;
    meios::ros_package_source ros({ws}, {}, silent);

    CHECK(ros.packages() == std::vector<std::string>{"catkin_rb"});
    ros_test::require_authorized(ros.locate("catkin_rb", ros_test::mesh), ws, ws / "repo");
}

TEST_CASE("a package.xml that dangles or links to a directory leaves the manifest.xml beside it to name the package after its directory", "[ros][link][discovery]")
{
    for(const bool dangling : {true, false})
    {
        INFO("dangling: " << dangling);
        const include_tree::tree held;
        const std::filesystem::path ws = held.root() / "ws";
        held.write("ws/fall/manifest.xml", ros_test::rosbuild_manifest);
        held.write("ws/fall/meshes/x.stl", "solid\n");
        std::filesystem::create_directories(held.root() / "elsewhere");
        const std::filesystem::path package_xml = ws / "fall" / "package.xml";
        if(!(dangling ? include_tree::linked(held.root() / "nowhere", package_xml) : ros_test::linked_directory(held.root() / "elsewhere", package_xml)))
            SKIP("this host cannot create a symlink");
        meios::log_sink silent;
        meios::ros_package_source ros({ws}, {}, silent);

        CHECK(ros.packages() == std::vector<std::string>{"fall"});
        ros_test::require_authorized(ros.locate("fall", ros_test::mesh), ws, ws / "fall");
    }
}

TEST_CASE("a package.xml that does not parse names no package, even beside a manifest.xml, and discovery warns naming the file", "[ros][discovery]")
{
    const include_tree::tree held;
    held.write("ws/bad/package.xml", "<package><name>bad");
    held.write("ws/both/package.xml", "<package><name>both");
    held.write("ws/both/manifest.xml", ros_test::rosbuild_manifest);
    meios::log_sink silent;
    meios::capturing_log_sink log{silent};
    const meios::ros_package_source ros({held.root() / "ws"}, {}, log);

    CHECK(ros.packages().empty());
    for(const std::string_view name : {"bad", "both"})
        CHECK(warned(log, "could not parse the ROS package manifest " + quoted(held.root() / "ws" / name / "package.xml")) == 1);
}

TEST_CASE("a package.xml with no name element, or an empty one, names no package, and discovery warns naming the file", "[ros][discovery]")
{
    const include_tree::tree held;
    held.write("ws/nameless/package.xml", "<package/>");
    held.write("ws/blank/package.xml", "<package><name> </name></package>");
    meios::log_sink silent;
    meios::capturing_log_sink log{silent};
    const meios::ros_package_source ros({held.root() / "ws"}, {}, log);

    CHECK(ros.packages().empty());
    for(const std::string_view name : {"nameless", "blank"})
        CHECK(warned(log, "the ROS package manifest " + quoted(held.root() / "ws" / name / "package.xml") + " holds no <name>") == 1);
}

#ifdef _WIN32
// A lone surrogate fails both the ANSI and the UTF-8 narrow conversion.
TEST_CASE("on Windows a package directory or an ament index entry whose name the active code page cannot spell is passed over with a warning, and the rest are listed",
          "[ros][discovery]")
{
    const include_tree::tree held;
    const std::filesystem::path unspellable = std::wstring{L'x', static_cast<wchar_t>(0xD800)};
    const std::filesystem::path ws          = held.root() / "ws";
    const std::filesystem::path entry       = held.root() / "pre" / "share" / "ament_index" / "resource_index" / "packages" / unspellable;
    held.write("ws/rb/manifest.xml", ros_test::rosbuild_manifest);
    std::filesystem::create_directories(ws / unspellable);
    std::ofstream(ws / unspellable / "manifest.xml") << ros_test::rosbuild_manifest;
    ros_test::ament_package(held.root() / "pre", "arm");
    std::ofstream(entry).close();
    REQUIRE(std::filesystem::is_regular_file(ws / unspellable / "manifest.xml"));
    REQUIRE(std::filesystem::is_regular_file(entry));
    meios::log_sink silent;
    meios::capturing_log_sink log{silent};
    const meios::ros_package_source ros({ws}, {held.root() / "pre"}, log);

    CHECK(ros.packages() == std::vector<std::string>{"arm", "rb"});
    CHECK(warned(log, "the active code page cannot spell its name") == 2);
}

TEST_CASE("on Windows a ROS_PACKAGE_PATH or AMENT_PREFIX_PATH element holding a character no code page can spell is read in full, and the packages under it are listed",
          "[ros][discovery]")
{
    const include_tree::tree held;
    const std::filesystem::path unspellable = held.root() / std::wstring{L'x', static_cast<wchar_t>(0xD800)};
    ros_test::ros1_package(unspellable / "ws" / "arm", "arm");
    ros_test::ament_package(unspellable / "pre", "amentpkg");
    REQUIRE(_wputenv_s(L"ROS_PACKAGE_PATH", (unspellable / "ws").c_str()) == 0);
    REQUIRE(_wputenv_s(L"AMENT_PREFIX_PATH", (unspellable / "pre").c_str()) == 0);
    meios::log_sink silent;
    const std::vector<std::string> listed = meios::ros_package_source::from_environment(silent).packages();
    _wputenv_s(L"ROS_PACKAGE_PATH", L"");
    _wputenv_s(L"AMENT_PREFIX_PATH", L"");

    CHECK(listed == std::vector<std::string>{"amentpkg", "arm"});
}
#endif

TEST_CASE("an ament index marker that is a directory, a dangling link or named with a leading dot names no package, so a later prefix's package of that name is found, "
          "and a link to a regular file names one",
          "[ros][link][discovery]")
{
    const include_tree::tree held;
    const std::filesystem::path first  = held.root() / "pre1";
    const std::filesystem::path index  = first / "share" / "ament_index" / "resource_index" / "packages";
    const std::filesystem::path second = ros_test::ament_package(held.root() / "pre2", "dir_marker");
    ros_test::ament_package(held.root() / "pre2", "dangling_marker");
    std::filesystem::create_directories(index / "dir_marker");
    held.write("pre1/share/ament_index/resource_index/packages/.hidden", "");
    held.write("pre1/elsewhere/linked_marker", "");
    for(const std::string_view name : {"dir_marker", "dangling_marker", "linked_marker"})
        held.write("pre1/share/" + std::string(name) + "/meshes/x.stl", "solid\n");
    if(!include_tree::linked(held.root() / "nowhere", index / "dangling_marker") || !include_tree::linked(first / "elsewhere" / "linked_marker", index / "linked_marker"))
        SKIP("this host cannot create a symlink");
    meios::log_sink silent;
    meios::ros_package_source ros({}, {first, held.root() / "pre2"}, silent);

    CHECK(ros.packages() == std::vector<std::string>{"dangling_marker", "dir_marker", "linked_marker"});
    ros_test::require_authorized(ros.locate("dir_marker", ros_test::mesh), second.parent_path(), second);
    ros_test::require_authorized(ros.locate("dangling_marker", ros_test::mesh), second.parent_path(), second.parent_path() / "dangling_marker");
    ros_test::require_authorized(ros.locate("linked_marker", ros_test::mesh), first / "share", first / "share" / "linked_marker");
}
