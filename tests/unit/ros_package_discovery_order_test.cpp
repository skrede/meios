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

namespace
{

// A directory's listing order differs between hosts, so a case reads it as the walk does.
bool first_listed(const std::filesystem::path &dir, const std::filesystem::path &one, const std::filesystem::path &other)
{
    for(const std::filesystem::directory_entry &entry : std::filesystem::directory_iterator(dir))
    {
        if(entry.path().filename() == one)
            return true;
        if(entry.path().filename() == other)
            return false;
    }
    return false;
}

std::filesystem::path served(const std::filesystem::path &ws)
{
    meios::log_sink silent;
    meios::ros_package_source ros({ws}, {}, silent);
    REQUIRE(ros.packages() == std::vector<std::string>{"p"});
    const std::optional<meios::resolved_asset> hit = ros.locate("p", ros_test::mesh);
    REQUIRE(hit.has_value());
    return hit->path();
}

std::filesystem::path seed_nested_and_direct(const std::filesystem::path &ws, bool container_first)
{
    std::filesystem::create_directories(ws / "u");
    std::filesystem::create_directories(ws / "v");
    const bool u_first = first_listed(ws, "u", "v");
    // The roles follow the order the host lists the two empty directories in, so each arrangement occurs on every host.
    const std::string container         = u_first == container_first ? "u" : "v";
    const std::string direct            = container == "u" ? "v" : "u";
    const std::filesystem::path deep    = ros_test::ros1_package(ws / container / "x" / "p", "p");
    const std::filesystem::path shallow = ros_test::ros1_package(ws / direct, "p");
    REQUIRE(first_listed(ws, container, direct) == container_first);
    return container_first ? deep : shallow;
}

}

TEST_CASE("of two package directories of one name under one ROS_PACKAGE_PATH entry, the one in the directory the entry lists first is served", "[ros][discovery]")
{
    const include_tree::tree held;
    const std::filesystem::path ws = held.root() / "ws";
    const std::filesystem::path a  = ros_test::ros1_package(ws / "a" / "p", "p");
    const std::filesystem::path b  = ros_test::ros1_package(ws / "b" / "p", "p");

    CHECK(std::filesystem::equivalent(served(ws), (first_listed(ws, "a", "b") ? a : b) / ros_test::mesh));
}

TEST_CASE("of a package nested below a plain directory and a package of the same name directly under a ROS_PACKAGE_PATH entry, the one a depth-first walk in listing "
          "order reaches first is served",
          "[ros][discovery]")
{
    const include_tree::tree held;
    for(const bool container_first : {true, false})
    {
        INFO("the directory holding the nested copy is listed " << (container_first ? "first" : "second"));
        const std::filesystem::path ws       = held.root() / (container_first ? "ws1" : "ws2");
        const std::filesystem::path expected = seed_nested_and_direct(ws, container_first);
        CHECK(std::filesystem::equivalent(served(ws), expected / ros_test::mesh));
    }
}
