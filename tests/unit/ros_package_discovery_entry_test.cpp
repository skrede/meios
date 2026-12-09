#include "discovery.h"

#include "xacro_include_tree.h"
#include "ros_package_fixture.h"

#include <meios/ros/ros_package_source.h>

#include <meios/io/resolved_asset.h>

#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/capturing_log_sink.h>

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <string>
#include <vector>
#include <optional>
#include <filesystem>
#include <string_view>

namespace
{

struct dotted_entry
{
    std::string_view entry;
    std::string_view from;
};

constexpr std::array<dotted_entry, 3> dotted_entries{{{".", "p"}, {"p/.", ""}, {"p/sub/..", ""}}};

void require_found_absolutely(meios::ros_package_source &ros, std::string_view name, const std::filesystem::path &package)
{
    const std::optional<meios::resolved_asset> hit = ros.locate(name, ros_test::mesh);
    REQUIRE(hit.has_value());
    REQUIRE(hit->spelled().has_value());
    CHECK(hit->spelled()->is_absolute());
    CHECK(std::filesystem::equivalent(*hit->spelled(), package / ros_test::mesh));
    ros_test::require_authorized(hit, package, package);
}

}

TEST_CASE("a ROS_PACKAGE_PATH entry spelled with a dot element that is itself a package found by its manifest.xml is named after its directory, and a find under it "
          "is absolute",
          "[ros][discovery]")
{
    for(const dotted_entry &dotted : dotted_entries)
    {
        INFO("entry " << dotted.entry);
        const include_tree::tree held;
        const std::filesystem::path package = held.root() / "p";
        held.write("p/manifest.xml", ros_test::rosbuild_manifest);
        held.write("p/sub/.keep", "");
        held.write("p/meshes/x.stl", "solid\n");
        const include_tree::working_directory at(held.root() / dotted.from);
        meios::log_sink silent;
        meios::ros_package_source ros({std::filesystem::path(dotted.entry)}, {}, silent);

        CHECK(ros.packages() == std::vector<std::string>{"p"});
        require_found_absolutely(ros, "p", package);
    }
}

TEST_CASE("a ROS_PACKAGE_PATH entry spelled with a dot element that is itself a package found by its package.xml is named after its name element, and a find "
          "under it is absolute",
          "[ros][discovery]")
{
    for(const dotted_entry &dotted : dotted_entries)
    {
        INFO("entry " << dotted.entry);
        const include_tree::tree held;
        const std::filesystem::path package = held.root() / "p";
        ros_test::ros1_package(package, "catkin_p");
        held.write("p/sub/.keep", "");
        const include_tree::working_directory at(held.root() / dotted.from);
        meios::log_sink silent;
        meios::ros_package_source ros({std::filesystem::path(dotted.entry)}, {}, silent);

        CHECK(ros.packages() == std::vector<std::string>{"catkin_p"});
        require_found_absolutely(ros, "catkin_p", package);
    }
}

TEST_CASE("a ROS package directory whose absolute path has no last element, the filesystem root, has no name to list it under, and discovery warns", "[ros][discovery]")
{
    const include_tree::tree held;
    meios::log_sink silent;
    meios::capturing_log_sink log{silent};

    CHECK(meios::detail::directory_name(held.root().root_path(), log).empty());
    REQUIRE(log.records().size() == 1);
    CHECK(log.records().front().message.find("has no name of its own") != std::string::npos);
    CHECK(meios::detail::directory_name(held.root() / "p" / "sub" / "..", log) == "p");
}

TEST_CASE("a ROS_PACKAGE_PATH entry that is itself a package and holds a CATKIN_IGNORE file is not listed, while the packages below it are, and a CATKIN_IGNORE "
          "directory hides nothing",
          "[ros][discovery]")
{
    const include_tree::tree held;
    const std::filesystem::path ignored = held.root() / "ignored";
    const std::filesystem::path kept    = held.root() / "kept";
    ros_test::ros1_package(ignored, "ignored");
    held.write("ignored/CATKIN_IGNORE", "");
    ros_test::ros1_package(ignored / "sub" / "below", "below");
    ros_test::ros1_package(kept, "kept");
    std::filesystem::create_directories(kept / "CATKIN_IGNORE");
    meios::log_sink silent;

    CHECK(meios::ros_package_source({ignored}, {}, silent).packages() == std::vector<std::string>{"below"});
    CHECK(meios::ros_package_source({kept}, {}, silent).packages() == std::vector<std::string>{"kept"});
}

TEST_CASE("a CATKIN_IGNORE below a ROS_PACKAGE_PATH entry hides its directory when it is a regular file or a link to one, and not when it is a directory or a "
          "dangling link",
          "[ros][link][discovery]")
{
    const include_tree::tree held;
    const std::filesystem::path ws     = held.root() / "ws";
    const std::filesystem::path marker = held.write("marker", "");
    for(const std::string_view group : {"file", "directory", "linked", "dangling"})
        ros_test::ros1_package(ws / group / "pkg", std::string(group) + "_pkg");
    held.write("ws/file/CATKIN_IGNORE", "");
    std::filesystem::create_directories(ws / "directory" / "CATKIN_IGNORE");
    if(!include_tree::linked(marker, ws / "linked" / "CATKIN_IGNORE") || !include_tree::linked(held.root() / "nowhere", ws / "dangling" / "CATKIN_IGNORE"))
        SKIP("this host cannot create a symlink");
    meios::log_sink silent;

    CHECK(meios::ros_package_source({ws}, {}, silent).packages() == std::vector<std::string>{"dangling_pkg", "directory_pkg"});
}

TEST_CASE("a ROS_PACKAGE_PATH entry spelled with .. after a link is read and named at the directory its text leads to, and the walk below it goes where the link "
          "leads",
          "[ros][link][discovery]")
{
    for(const bool in_entry : {true, false})
    {
        INFO("manifest " << (in_entry ? "in the entry's text" : "where the link leads"));
        const include_tree::tree held;
        const std::filesystem::path package = held.root() / "p";
        held.write("other/x/.keep", "");
        ros_test::ros1_package(held.root() / "other" / "q", "q");
        if(!ros_test::linked_directory(held.root() / "other" / "x", package / "sub"))
            SKIP("this host cannot create a symlink");
        if(std::filesystem::weakly_canonical(package / "sub" / "..") == std::filesystem::weakly_canonical(package))
            SKIP("this host resolves the parent step before the link, so the walk below the entry is the package directory itself");
        held.write(in_entry ? "p/manifest.xml" : "other/manifest.xml", ros_test::rosbuild_manifest);
        held.write("p/meshes/x.stl", "solid\n");
        meios::log_sink silent;
        meios::ros_package_source ros({package / "sub" / ".."}, {}, silent);

        CHECK(ros.packages() == (in_entry ? std::vector<std::string>{"p", "q"} : std::vector<std::string>{"q"}));
        if(in_entry)
            require_found_absolutely(ros, "p", package);
    }
}
