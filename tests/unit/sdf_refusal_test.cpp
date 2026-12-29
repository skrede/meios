#include "sdf_fixture.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstdint>
#include <utility>

using meios::diagnostic_code;

namespace
{

constexpr meios::strictness settings[] = {meios::strictness::fail, meios::strictness::warn, meios::strictness::skip};

struct refused
{
    std::string naming;
    std::string text;
};

const std::string plain_model = "<model name=\"arm\"><link name=\"base\"/></model>";

std::string with_link(const std::string &body)
{
    return in_model("\n" + body + "<link name=\"base\"/>");
}

std::string on_inertial(const std::string &value)
{
    return in_link("\n<inertial auto=\"" + value + "\">" + whole_inertial.substr(std::string("<inertial>").size()));
}

std::string placed_by(const std::string &value)
{
    return in_sdf("\n<model name=\"arm\" placement_frame=\"" + value + "\"><link name=\"base\"/></model>");
}

// The construct begins on line 2.
const std::vector<refused> &refused_constructs()
{
    static const std::vector<refused> constructs = {
            {"<include>", in_sdf("\n<include><uri>model://hand</uri></include>")},
            {"<include>", in_model("\n<include><uri>model://hand</uri></include>")},
            {"<include>", in_link("\n<include><uri>model://hand</uri></include>")},
            {"<include>", in_link("<visual name=\"shell\"><geometry><box><size>1 1 1</size></box>\n<include/></geometry></visual>")},
            {"<model name='hand'>", with_link("<model name=\"hand\"><link name=\"palm\"/></model>")},
            {"<world name='lab'>", in_sdf("\n<world name=\"lab\">" + plain_model + "</world>")},
            {"<actor name='walker'>", in_sdf("\n<actor name=\"walker\"/>" + plain_model)},
            {"<gripper name='grip'>", with_link("<gripper name=\"grip\"/>")},
            {"<model_state name='rest'>", with_link("<model_state name=\"rest\"/>")},
            {"<static>", with_link("<static>true</static>")},
            {"<static>", with_link("<static> 1 </static>")},
            {"<static>", with_link("<static>ture</static>")},
            {"<kinematic>", in_link("\n<kinematic>True</kinematic>")},
            {"<kinematic>", in_link("\n<kinematic><![CDATA[1]]></kinematic>")},
            {"'auto'", on_inertial("true")},
            {"'auto'", on_inertial("flase")},
            {"'auto'", on_inertial("")},
            {"'placement_frame'", placed_by("base")},
            {"<joint name='elbow'>", with_link("<joint name=\"elbow\" type=\"universal\"><parent>base</parent><child>base</child></joint>")},
    };
    return constructs;
}

// Refused as well, though not for the construct.
const std::vector<refused> &refused_otherwise()
{
    static const std::vector<refused> others = {
            {"<gravity>", in_link("<gravity/>\n<gravity/>")},
            {"<topic>", in_link("<sensor name=\"imu0\" type=\"imu\"><topic/>\n<topic/></sensor>")},
            {"<link>", in_model("\n<link/>")},
            {"'base'", in_model("<link name=\"base\"/>\n<link name=\"base\"/>")},
            {"<sensor name='imu0'>", in_link("\n<sensor name=\"imu0\"/>")},
            {"<joint name='elbow'>", with_link("<joint name=\"elbow\"><parent>base</parent><child>base</child></joint>")},
            {"<joint name='elbow'>", with_link("<joint name=\"elbow\" type=\"hinge\"><parent>base</parent><child>base</child></joint>")},
            {"<plugin name='drive'>", with_link("<plugin name=\"drive\" filename=\"libdrive.so\"/>")},
    };
    return others;
}

sdf_reading read_at(meios::strictness strict, const std::string &text)
{
    sdf_setup setup;
    setup.strict = strict;
    return read_sdf(text, setup);
}

void check_silent(const std::string &text)
{
    CAPTURE(text);
    const sdf_reading out = read_sdf(text);
    CHECK(out.records.empty());
    CHECK(out.sink.links.size() == 1);
}

}

TEST_CASE("a construct the reader cannot honor refuses the document at every setting", "[sdf][refusal]")
{
    for(const refused &one : refused_constructs())
        for(const meios::strictness strict : settings)
        {
            CAPTURE(one.text);
            const sdf_reading out = read_at(strict, one.text);
            CHECK(out.sink.calls.empty());
            CHECK(out.errors == 1);
            CHECK_FALSE(parsed_whole(out));
            REQUIRE(out.records.size() == 1);
            CHECK(out.records.front().code == diagnostic_code::unsupported_construct);
            CHECK(out.records.front().loc.line == 2);
            CHECK(out.records.front().message.find(one.naming) != std::string::npos);
        }
}

TEST_CASE("a document with one fault of any kind gives the sink no call", "[sdf][refusal]")
{
    std::vector<refused> all = refused_constructs();
    all.insert(all.end(), refused_otherwise().begin(), refused_otherwise().end());
    for(const refused &one : all)
        for(const meios::strictness strict : settings)
        {
            CAPTURE(one.text);
            const sdf_reading out = read_at(strict, one.text);
            CHECK(out.sink.calls.empty());
            REQUIRE(out.records.size() == 1);
            CHECK(out.records.front().loc.line == 2);
            CHECK(out.records.front().message.find(one.naming) != std::string::npos);
        }
}

TEST_CASE("a value that leaves the robot as it is passes in silence", "[sdf][refusal]")
{
    for(const char *body : {"<static>false</static>", "<static/>", "<static> </static>", "<static>0</static>", "<static>FALSE</static>"})
        check_silent(with_link(body));
    for(const char *body : {"<kinematic>0</kinematic>", "<kinematic>False</kinematic>", "<kinematic/>"})
        check_silent(in_link(body));
    for(const char *value : {"false", "0", " False "})
        check_silent(on_inertial(value));
    for(const char *value : {"", " "})
        check_silent(placed_by(value));
}

TEST_CASE("a refused attribute is reported at its value", "[sdf][refusal]")
{
    const std::string text = placed_by("base");
    const sdf_reading out  = read_sdf(text);
    REQUIRE(out.records.size() == 1);
    CHECK(out.records.front().loc.column == static_cast<std::int32_t>(text.find("base\"><link") - text.find('\n')));
}

TEST_CASE("one read reports every fault of a document in its order", "[sdf][refusal]")
{
    const std::string links = "<link name=\"base\">\n<kinematic>1</kinematic>\n<visual>\n<plugin name=\"glow\"/>" + whole_geometry + "</visual></link>\n<link name=\"base\"/>";
    const std::string body  = "\n<joint name=\"elbow\" type=\"universal\"/>\n<pose/>\n<pose/>\n" + links + "</model>\n<world name=\"lab\"/>";
    const sdf_reading out   = read_sdf("<sdf version=\"1.12\"><model>" + body + "</sdf>");
    std::vector<std::pair<diagnostic_code, std::int32_t>> found;
    for(const meios::captured_diagnostic &one : out.records)
        found.emplace_back(one.code, one.loc.line);
    CHECK(found ==
          std::vector<std::pair<diagnostic_code, std::int32_t>>{
                  {diagnostic_code::empty_name, 1},
                  {diagnostic_code::unsupported_construct, 2},
                  {diagnostic_code::unsupported_construct, 4},
                  {diagnostic_code::unsupported_construct, 6},
                  {diagnostic_code::empty_name, 7},
                  {diagnostic_code::plugin_refused, 8},
                  {diagnostic_code::duplicate_name, 9},
                  {diagnostic_code::unsupported_construct, 10},
          });
    CHECK(out.sink.calls.empty());
}
