#include "xacro_include_tree.h"
#include "urdf_extension_probe.h"

#include <meios/urdf.h>

#include <meios/diagnostic/log_sink.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <algorithm>
#include <filesystem>

// The included block's two-line text is what puts the link on the second line of the expanded text.
TEST_CASE("an extension of a xacro document is located in the expanded text of the top-level file", "[urdf][extension][xacro]")
{
    const include_tree::tree held;
    held.write("inc.xacro", include_tree::robot("\n\n\n<gazebo>one\ntwo</gazebo>"));
    const std::filesystem::path top = held.write("top.xacro",
                                                 "<robot name=\"r\" xmlns:sim=\"urn:sim\" xmlns:xacro=\"http://www.ros.org/wiki/xacro\">\n\n\n" + include_tree::include("inc.xacro") +
                                                         "\n<link name=\"base_link\">\n<sim:plugin/>\n<mystery/>\n</link>\n</robot>");
    meios::log_sink silent;
    const meios::expected<meios::load_result, meios::load_error> loaded = meios::load_urdf(top, meios::urdf_load_options{}, silent);

    REQUIRE(loaded.has_value());
    const reading result{loaded->robot, loaded->diagnostics};
    REQUIRE(placed(result) == std::vector<std::string>{"gazebo @ robot::0:", "plugin @ link:base_link:0:"});
    const auto unknown = std::ranges::find(result.records, meios::diagnostic_code::unknown_element, &meios::captured_diagnostic::code);
    REQUIRE(unknown != result.records.end());
    CHECK(unknown->loc.line == 2);

    const meios::extension &included = result.robot.extensions[0];
    const meios::extension &written  = result.robot.extensions[1];
    CHECK(included.loc.file == top);
    CHECK(included.loc.line == 1);
    CHECK(written.loc.file == top);
    CHECK(written.loc.line == unknown->loc.line);
}

TEST_CASE("a foreign element of an included file keeps the namespace that file binds its prefix to", "[urdf][extension][xacro]")
{
    const include_tree::tree held;
    held.write("inc.xacro", R"(<robot xmlns:a="urn:2"><a:x/></robot>)");
    const std::string opens         = R"(<robot name="r" xmlns:a="urn:1" xmlns:xacro="http://www.ros.org/wiki/xacro">)";
    const std::filesystem::path top = held.write("top.xacro", opens + include_tree::include("inc.xacro") + R"(<a:y/><link name="base_link"/></robot>)");
    meios::log_sink silent;
    const meios::expected<meios::load_result, meios::load_error> loaded = meios::load_urdf(top, meios::urdf_load_options{}, silent);

    REQUIRE(loaded.has_value());
    REQUIRE(loaded->robot.extensions.size() == 2);
    CHECK(loaded->robot.extensions[0].local == "x");
    CHECK(loaded->robot.extensions[0].ns == "urn:2");
    CHECK(loaded->robot.extensions[1].local == "y");
    CHECK(loaded->robot.extensions[1].ns == "urn:1");
}

TEST_CASE("an included macro's foreign element keeps its file's namespace when another include calls it", "[urdf][extension][xacro]")
{
    const std::string xacro = R"( xmlns:xacro="http://www.ros.org/wiki/xacro">)";
    const include_tree::tree held;
    held.write("x.xacro", R"(<robot xmlns:a="urn:1" xmlns:q="urn:q2")" + xacro + R"(<xacro:macro name="m"><a:x/></xacro:macro></robot>)");
    held.write("y.xacro", R"(<robot xmlns:a="urn:2")" + xacro + "<xacro:m/></robot>");
    const std::filesystem::path top = held.write("top.xacro", R"(<robot name="r" xmlns:a="urn:1" xmlns:q="urn:q1")" + xacro + include_tree::include("x.xacro") +
                                                                      include_tree::include("y.xacro") + R"(<link name="base_link"/></robot>)");
    meios::log_sink silent;
    const meios::expected<meios::load_result, meios::load_error> loaded = meios::load_urdf(top, meios::urdf_load_options{}, silent);

    REQUIRE(loaded.has_value());
    REQUIRE(loaded->robot.extensions.size() == 1);
    CHECK(loaded->robot.extensions[0].ns == "urn:1");
}

TEST_CASE("a prefixed attribute set by xacro:attribute takes the binding of the element it lands on", "[urdf][extension][xacro]")
{
    const std::string xacro = R"( xmlns:xacro="http://www.ros.org/wiki/xacro">)";
    const std::string sets  = R"(<xacro:attribute name="a:k" value="v"/>)";
    const include_tree::tree held;
    held.write("inc.xacro", R"(<robot xmlns:a="urn:2")" + xacro + sets + "</robot>");
    const std::string macro         = R"(<xacro:macro name="m" xmlns:a="urn:2">)" + sets + "</xacro:macro>";
    const std::string calls         = R"(<link name="base_link" xmlns:a="urn:3"><xacro:m/></link></robot>)";
    const std::filesystem::path top = held.write("top.xacro", R"(<robot name="r" xmlns:a="urn:1")" + xacro + include_tree::include("inc.xacro") + macro + calls);
    meios::log_sink silent;
    const meios::expected<meios::load_result, meios::load_error> loaded = meios::load_urdf(top, meios::urdf_load_options{}, silent);

    REQUIRE(loaded.has_value());
    CHECK(placed({loaded->robot, loaded->diagnostics}) == std::vector<std::string>{"k @ robot::0:", "k @ link:base_link:0:"});
    REQUIRE(loaded->robot.extensions.size() == 2);
    CHECK(loaded->robot.extensions[0].ns == "urn:1");
    CHECK(loaded->robot.extensions[1].ns == "urn:3");
}
