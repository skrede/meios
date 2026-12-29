#include "sdf_tree.h"
#include "sdf_fixture.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>

using meios::diagnostic_code;

namespace
{

struct repeated
{
    std::string naming;
    std::string text;
};

std::string in_sensor(const std::string &body)
{
    return in_link("<sensor name=\"imu0\" type=\"imu\">" + body + "</sensor>");
}

std::string shown(const std::string &name)
{
    return "<visual name=\"" + name + "\">" + whole_geometry + "</visual>";
}

// The second one begins on line 2.
const std::vector<repeated> &repeats()
{
    static const std::vector<repeated> all = {
            {"<inertial>", in_link(whole_inertial + "\n" + whole_inertial)},
            {"<geometry>", in_link("<visual name=\"shell\">" + whole_geometry + "\n" + whole_geometry + "</visual>")},
            {"<model name='leg'>", in_sdf("<model name=\"arm\"><link name=\"base\"/></model>\n<model name=\"leg\"><link name=\"hip\"/></model>")},
            {"<child>", in_model("<link name=\"base\"/><joint name=\"elbow\" type=\"fixed\"><child>base</child>\n<child>base</child><parent>base</parent></joint>")},
            {"<gravity>", in_link("<gravity>true</gravity>\n<gravity>true</gravity>")},
            {"<static>", in_model("<static>false</static>\n<static>true</static><link name=\"base\"/>")},
            {"<topic>", in_sensor("<topic>a</topic>\n<topic>b</topic>")},
            {"<imu>", in_sensor("<imu/>\n<imu/>")},
            {"<image>", in_sensor("<camera name=\"left\"><image/>\n<image/></camera>")},
            {"<linear>", in_link("<velocity_decay><linear>0</linear>\n<linear>0</linear></velocity_decay>")},
    };
    return all;
}

void check_written_twice(const sdf_reading &out, const std::vector<std::int32_t> &lines)
{
    CHECK(out.sink.calls.empty());
    REQUIRE(out.errors == lines.size());
    std::vector<std::int32_t> found;
    for(const meios::captured_diagnostic &one : out.records)
        if(one.code == diagnostic_code::unsupported_construct && one.message.find("written twice") != std::string::npos)
            found.push_back(one.loc.line);
    CHECK(found == lines);
}

}

TEST_CASE("an element that may stand once and is written twice refuses at the second one", "[sdf][repeat]")
{
    for(const repeated &one : repeats())
        for(const meios::strictness strict : {meios::strictness::fail, meios::strictness::warn, meios::strictness::skip})
        {
            CAPTURE(one.text);
            sdf_setup setup;
            setup.strict          = strict;
            const sdf_reading out = read_sdf(one.text, setup);
            check_written_twice(out, {2});
            CHECK(coded(out, diagnostic_code::unsupported_construct, one.naming) == 1);
        }
}

TEST_CASE("every one after the first is reported", "[sdf][repeat]")
{
    check_written_twice(read_sdf(in_link("<pose/>\n<pose/>\n<pose/>")), {2, 3});
}

TEST_CASE("the first of two refused elements is refused for what it says", "[sdf][repeat]")
{
    const sdf_reading out = read_sdf(in_model("<static>true</static>\n<static>true</static><link name=\"base\"/>"));
    CHECK(out.errors == 2);
    CHECK(coded(out, diagnostic_code::unsupported_construct, "written twice") == 1);
    REQUIRE(out.records.size() == 2);
    CHECK(out.records.back().message.find("written twice") != std::string::npos);
}

TEST_CASE("elements that may stand any number of times do not refuse", "[sdf][repeat]")
{
    const std::string sensors = "<sensor name=\"a\" type=\"imu\"/><sensor name=\"b\" type=\"imu\"/>";
    for(const std::string &text : {in_link(sensors), in_link(shown("a") + shown("b")), in_link("<sim:tag/><sim:tag/>"), in_model("<link name=\"base\"/><link name=\"tip\"/>")})
    {
        CAPTURE(text);
        const sdf_reading out = read_sdf(text);
        CHECK(out.records.empty());
        CHECK_FALSE(out.sink.links.empty());
    }
}

TEST_CASE("every camera of a sensor arrives, in document order and without a word", "[sdf][repeat]")
{
    const std::string cameras = "<camera name=\"left\"><horizontal_fov>1</horizontal_fov></camera><update_rate>30</update_rate><camera name=\"right\"/><camera name=\"right\"/>";
    for(const char *type : {"multicamera", "camera"})
    {
        CAPTURE(type);
        const sdf_reading out = read_sdf(in_link("<sensor name=\"eyes\" type=\"" + std::string(type) + "\">" + cameras + "</sensor>"));
        CHECK(out.records.empty());
        CHECK(out.claims == meios::all_claims);
        REQUIRE(out.sink.extensions.size() == 1);
        CHECK(written(out.sink.extensions.front()) ==
              "sensor name='eyes' type='" + std::string(type) + "' (camera name='left' (horizontal_fov \"1\")) (update_rate \"30\") (camera name='right') (camera name='right')");
    }
}

TEST_CASE("two unknown elements of one name are two unknown elements", "[sdf][repeat]")
{
    for(const std::string &text : {in_link("<gravty/><gravty/>"), in_sensor("<tpic/><tpic/>")})
    {
        const sdf_reading out = read_sdf(text);
        CHECK(out.errors == 0);
        CHECK(coded(out, diagnostic_code::unknown_element) == 2);
        CHECK(out.sink.links.size() == 1);
    }
}

TEST_CASE("one name in two parents is no repeat", "[sdf][repeat]")
{
    const std::string friction = "<surface><friction><ode><fdir1>1 0 0</fdir1></ode><bullet><fdir1>1 0 0</fdir1></bullet></friction></surface>";
    const sdf_reading out      = read_sdf(in_link("<pose/><collision name=\"hull\"><pose/>" + whole_geometry + friction + "</collision>" + shown("a")));
    CHECK(out.records.empty());
    CHECK(out.sink.links.size() == 1);
}

TEST_CASE("a refused construct and a repeat are reported in document order", "[sdf][repeat]")
{
    const std::string text = in_sdf("<model name=\"arm\">\n<joint name=\"elbow\" type=\"universal\"/><pose/>\n<pose/><link name=\"base\"/></model>\n<world name=\"lab\"/>");
    const sdf_reading out  = read_sdf(text);
    CHECK(coded(out, diagnostic_code::unsupported_construct) == 3);
    REQUIRE(out.records.size() == 3);
    for(std::size_t at = 0; at < out.records.size(); ++at)
        CHECK(out.records[at].loc.line == static_cast<std::int32_t>(at) + 2);
}
