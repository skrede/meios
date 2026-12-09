#include "xacro_include_tree.h"
#include "ros_package_fixture.h"

#include <meios/ros/ros_package_source.h>

#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/capturing_log_sink.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <filesystem>

#ifndef _WIN32
// Windows can report a regular file read as a directory as a missing path, which is passed over silently.
TEST_CASE("an ament prefix whose index path holds a regular file is passed over, discovery warns naming the index, and a later prefix's packages are listed", "[ros][discovery]")
{
    const include_tree::tree held;
    const std::filesystem::path index = held.root() / "pre1" / "share" / "ament_index" / "resource_index" / "packages";
    ros_test::write_file(index, "");
    ros_test::ament_package(held.root() / "pre2", "p2");
    meios::log_sink silent;
    meios::capturing_log_sink log{silent};
    const meios::ros_package_source ros({}, {held.root() / "pre1", held.root() / "pre2"}, log);

    CHECK(ros.packages() == std::vector<std::string>{"p2"});
    REQUIRE(log.records().size() == 1);
    CHECK(log.records().front().message.find("could not read the directory \"" + index.string() + "\" under an ament prefix") != std::string::npos);
}
#endif

TEST_CASE("an ament prefix that holds no ament index is passed over without a warning, and a later prefix's packages are listed", "[ros][discovery]")
{
    const include_tree::tree held;
    std::filesystem::create_directories(held.root() / "pre1");
    ros_test::ament_package(held.root() / "pre2", "p2");
    meios::log_sink silent;
    meios::capturing_log_sink log{silent};
    const meios::ros_package_source ros({}, {held.root() / "pre1", held.root() / "pre2"}, log);

    CHECK(ros.packages() == std::vector<std::string>{"p2"});
    CHECK(log.records().empty());
}
