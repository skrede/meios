#include "urdf_extension_probe.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <filesystem>

namespace
{

struct event_sink
{
    std::vector<std::string> events;

    void on_robot(const meios::robot_info &item)
    {
        events.push_back("robot " + item.name);
    }

    void on_material(const meios::material<double> &item)
    {
        events.push_back("material " + item.name);
    }

    void on_link(const meios::link<double> &item)
    {
        events.push_back("link " + item.name);
    }

    void on_joint(const meios::joint<double> &item)
    {
        events.push_back("joint " + item.name);
    }

    void on_extension(const meios::extension &item)
    {
        events.push_back("extension " + item.local);
    }

    void finish()
    {
        events.emplace_back("finish");
    }
};

}

TEST_CASE("a robot-level gazebo block arrives as a located tree and warns nothing", "[urdf][extension]")
{
    const reading result = read_text(R"(<robot name="r"><link name="base_link"/><gazebo reference="base_link"><mu1>0.2</mu1></gazebo></robot>)");

    CHECK(result.records.empty());
    REQUIRE(result.robot.extensions.size() == 1);
    const meios::extension &block = result.robot.extensions.front();
    CHECK(block.kind == meios::extension_kind::element);
    CHECK(block.ns.empty());
    CHECK(block.local == "gazebo");
    CHECK(block.text.empty());
    CHECK(block.loc.line == 1);
    CHECK(block.loc.file == "inline.urdf");
    CHECK(placed(result) == std::vector<std::string>{"gazebo @ robot::0:"});
    REQUIRE(block.attributes.size() == 1);
    CHECK(block.attributes.front().ns.empty());
    CHECK(block.attributes.front().local == "reference");
    CHECK(block.attributes.front().value == "base_link");
    REQUIRE(block.children.size() == 1);
    CHECK(block.children.front().local == "mu1");
    CHECK(block.children.front().text == "0.2");
}

TEST_CASE("an extension reaches a sink after the joints and before finish", "[urdf][extension]")
{
    const std::filesystem::path document = std::filesystem::path{MEIOS_URDF_FIXTURE_DIR} / "profile" / "extension_block.urdf";
    meios::log_sink silent;
    event_sink sink;
    const meios::load_summary summary = meios::load_urdf_into(document, meios::urdf_load_options{}, sink, silent);

    CHECK(sink.events == std::vector<std::string>{"robot extension_block", "link base_link", "link arm_link", "joint shoulder", "extension gazebo", "finish"});
    CHECK(summary.diagnostics.empty());
    CHECK(meios::has(summary.claims, meios::completeness::parsed));
}

TEST_CASE("an empty block arrives with no attributes, no children and no text", "[urdf][extension]")
{
    const reading result = read_text(in_robot("<link name=\"base_link\"/>\n<gazebo/>"));

    REQUIRE(result.robot.extensions.size() == 1);
    const meios::extension &block = result.robot.extensions.front();
    CHECK(block.attributes.empty());
    CHECK(block.children.empty());
    CHECK(block.text.empty());
    CHECK(block.loc.line == 2);
}

TEST_CASE("a foreign element under a link arrives with its namespace, content and line", "[urdf][extension]")
{
    const reading result = read_text("<robot name=\"r\">\n<link name=\"base_link\">\n"
                                     "<sim:plugin xmlns:sim=\"urn:sim\" sim:rate=\"10\" mode=\"fast\"><sim:arg>x</sim:arg> on </sim:plugin>\n</link></robot>");

    CHECK(result.records.empty());
    REQUIRE(placed(result) == std::vector<std::string>{"plugin @ link:base_link:0:"});
    const meios::extension &plugin = result.robot.extensions.front();
    CHECK(plugin.ns == "urn:sim");
    CHECK(plugin.text == "on");
    CHECK(plugin.loc.line == 3);
    REQUIRE(plugin.attributes.size() == 2);
    CHECK(plugin.attributes[0].ns == "urn:sim");
    CHECK(plugin.attributes[0].local == "rate");
    CHECK(plugin.attributes[0].loc.line == 3);
    CHECK(plugin.attributes[1].ns.empty());
    REQUIRE(plugin.children.size() == 1);
    CHECK(plugin.children.front().ns == "urn:sim");
    CHECK(plugin.children.front().text == "x");
}

TEST_CASE("a block keeps an empty namespace under a default declaration that its children take", "[urdf][extension]")
{
    const reading result = read_text(in_robot(R"(<link name="base_link"/><gazebo xmlns="urn:g"><mu1/></gazebo>)"));

    REQUIRE(result.robot.extensions.size() == 1);
    CHECK(result.robot.extensions.front().ns.empty());
    REQUIRE(result.robot.extensions.front().children.size() == 1);
    CHECK(result.robot.extensions.front().children.front().ns == "urn:g");
}

TEST_CASE("namespaces that differ only in case stay apart", "[urdf][extension]")
{
    const reading result = read_text(in_link(R"(<a:x xmlns:a="urn:A"/><a:x xmlns:a="urn:a"/>)"));

    REQUIRE(result.robot.extensions.size() == 2);
    CHECK(result.robot.extensions[0].ns == "urn:A");
    CHECK(result.robot.extensions[1].ns == "urn:a");
}
