#include "sdf_fixture.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <utility>

using meios::diagnostic_code;

namespace
{

using finding = std::pair<diagnostic_code, std::int32_t>;

std::vector<finding> found_in(const sdf_reading &out)
{
    std::vector<finding> all;
    for(const meios::captured_diagnostic &one : out.records)
        all.emplace_back(one.code, one.loc.line);
    return all;
}

// The body begins on line 2.
sdf_reading read_link(const std::string &body)
{
    return read_sdf(in_link("\n" + body));
}

// The meshes of these documents name no file, which is not what they are about.
sdf_setup without_files()
{
    sdf_setup setup;
    setup.on_missing = meios::missing_asset::skip;
    return setup;
}

sdf_reading read_sensor(const std::string &body, const std::string &more = {})
{
    return read_link("<sensor name=\"imu0\" type=\"imu\"" + more + ">\n" + body + "</sensor>");
}

std::string shown(const std::string &name, const std::string &shape)
{
    const std::string pose = "<pose relative_to=\"\" rotation_format=\"euler_rpy\" degrees=\"false\">0 0 0 0 0 0</pose>";
    return "<visual name=\"" + name + "\">" + pose + "<geometry>" + shape + "</geometry><material><diffuse>1 0 0 1</diffuse></material></visual>";
}

std::string touched(const std::string &surface)
{
    return "<collision name=\"hull\"><pose/>" + whole_geometry + surface + "</collision>";
}

std::string friction()
{
    return "<surface><friction><ode><mu>0.5</mu><mu2>0.4</mu2><fdir1>1 0 0</fdir1><slip1>0.1</slip1><slip2>0.2</slip2></ode>"
           "<bullet><friction>0.5</friction><friction2>0.4</friction2><fdir1>1 0 0</fdir1><rolling_friction>0.3</rolling_friction></bullet></friction></surface>";
}

std::string whole_link()
{
    const std::string shapes = shown("a", "<box><size>1 2 3</size></box>") + shown("b", "<sphere><radius>1</radius></sphere>") +
            shown("c", "<cylinder><radius>1</radius><length>2</length></cylinder>") + shown("d", "<mesh><uri>model://arm/a.stl</uri><scale>1 1 1</scale></mesh>");
    return "<link name=\"base\"><pose/>" + whole_inertial + shapes + touched(friction()) + "</link>";
}

}

TEST_CASE("the names the reader reads give no diagnostic", "[sdf][vocabulary]")
{
    const sdf_reading out = read_sdf(in_sdf("<model name=\"arm\" placement_frame=\"\"><pose/>" + whole_link() + "</model>"), without_files());
    CHECK(found_in(out).empty());
    CHECK(parsed_whole(out));
    CHECK(out.sink.links.size() == 1);
    CHECK(read_link("<inertial auto=\"false\">" + whole_inertial.substr(std::string("<inertial>").size())).records.empty());
}

TEST_CASE("a valid element the reader does not model is named once and withdraws the claim", "[sdf][vocabulary]")
{
    const sdf_reading out = read_link("<gravity>false</gravity>");
    CHECK(found_in(out) == std::vector<finding>{{diagnostic_code::unsupported_element, 2}});
    CHECK(coded(out, diagnostic_code::unsupported_element, "<gravity>") == 1);
    CHECK(coded(out, diagnostic_code::unsupported_element, "<link name='base'>") == 1);
    CHECK_FALSE(parsed_whole(out));
    CHECK(out.errors == 0);
    CHECK(out.sink.links.size() == 1);
}

TEST_CASE("a misspelled element and a misspelled attribute are dropped with a word", "[sdf][vocabulary]")
{
    const sdf_reading element = read_link("<gravty>true</gravty>");
    CHECK(found_in(element) == std::vector<finding>{{diagnostic_code::unknown_element, 2}});
    CHECK(coded(element, diagnostic_code::unknown_element, "dropping unrecognized element <gravty>") == 1);
    CHECK_FALSE(parsed_whole(element));

    const std::string text      = in_model("\n<link name=\"base\" nam='x'/>");
    const sdf_reading attribute = read_sdf(text);
    REQUIRE(found_in(attribute) == std::vector<finding>{{diagnostic_code::unknown_attribute, 2}});
    CHECK(attribute.records.front().message.find("dropping unrecognized attribute 'nam' on <link name='base'>") != std::string::npos);
    CHECK(attribute.records.front().loc.column == static_cast<std::int32_t>(text.find("x'/>") - text.find('\n')));
}

TEST_CASE("content of another namespace is nobody's fault", "[sdf][vocabulary]")
{
    const std::string marked = "<inertial><mass sim:source=\"cad\">" + whole_inertial.substr(std::string("<inertial><mass>").size());
    const sdf_reading out    = read_link("<sim:tag><gravty nam=\"x\"/></sim:tag>" + marked);
    CHECK(out.records.empty());
    CHECK(out.claims == meios::all_claims);
}

TEST_CASE("a sensor is delivered as written, and a name no sensor has is named", "[sdf][vocabulary]")
{
    const std::string imu   = "<imu><angular_velocity><x><noise type=\"gaussian\"><mean>0</mean><stddev>0.009</stddev></noise></x></angular_velocity></imu>";
    const sdf_reading known = read_sensor("<always_on>1</always_on><update_rate>200</update_rate>" + imu);
    CHECK(known.records.empty());
    CHECK(known.claims == meios::all_claims);

    const sdf_reading out = read_sensor("<imu><nois/></imu>", " typ=\"x\"");
    CHECK(found_in(out) == std::vector<finding>{{diagnostic_code::unknown_attribute, 2}, {diagnostic_code::unknown_element, 3}});
    CHECK(coded(out, diagnostic_code::unknown_attribute, "'typ' on <sensor name='imu0'> is delivered as written") == 1);
    CHECK(coded(out, diagnostic_code::unknown_element, "<nois> under <imu> is delivered as written") == 1);
}

TEST_CASE("a misspelled name inside an unmodeled element is named after the element", "[sdf][vocabulary]")
{
    const sdf_reading out = read_link("<velocity_decay>\n<linaer>1</linaer></velocity_decay>");
    CHECK(found_in(out) == std::vector<finding>{{diagnostic_code::unsupported_element, 2}, {diagnostic_code::unknown_element, 3}});
    CHECK(coded(out, diagnostic_code::unknown_element, "<linaer> under <velocity_decay> is delivered as written") == 1);
}

TEST_CASE("one name is judged by the element that holds it", "[sdf][vocabulary]")
{
    CHECK(read_link(touched(friction())).records.empty());

    const sdf_reading misplaced = read_link(touched("<mu>0.5</mu>"));
    CHECK(found_in(misplaced) == std::vector<finding>{{diagnostic_code::unknown_element, 2}});

    const sdf_reading contact = read_link(touched("<surface>\n<contact>\n<ode><kp>5</kp></ode></contact></surface>"));
    CHECK(found_in(contact) == std::vector<finding>{{diagnostic_code::unsupported_element, 3}});
    CHECK(coded(contact, diagnostic_code::unsupported_element, "<contact>") == 1);
}

TEST_CASE("a valid attribute the reader does not model is named unless it is empty", "[sdf][vocabulary]")
{
    const std::string link     = "<link name=\"base\"/></model>";
    const sdf_reading declared = read_sdf(in_sdf("<model name=\"arm\" canonical_link=\"base\">" + link));
    CHECK(found_in(declared) == std::vector<finding>{{diagnostic_code::unsupported_element, 1}});
    CHECK(coded(declared, diagnostic_code::unsupported_element, "attribute 'canonical_link' on <model name='arm'>") == 1);
    CHECK(read_sdf(in_sdf("<model name=\"arm\" canonical_link=\"\">" + link)).records.empty());

    const std::string mesh = "<uri>model://arm/a.stl</uri></mesh>";
    CHECK(found_in(read_sdf(in_link("\n" + shown("a", "<mesh optimization=\"convex_hull\">" + mesh)), without_files())) ==
          std::vector<finding>{{diagnostic_code::unsupported_element, 2}});
}

TEST_CASE("of an attribute written twice the first counts", "[sdf][vocabulary]")
{
    sdf_setup setup;
    setup.strict = meios::strictness::skip;
    CHECK(read_sdf(in_sdf("<model name=\"arm\" canonical_link=\"\" canonical_link=\"base\"><link name=\"base\"/></model>"), setup).records.empty());
    CHECK(read_sdf(in_sdf("<model name=\"arm\" canonical_link=\"base\" canonical_link=\"base\"><link name=\"base\"/></model>"), setup).records.size() == 1);
}

TEST_CASE("content xacro should have expanded is unknown", "[sdf][vocabulary]")
{
    const sdf_reading element = read_link("<xacro:if value=\"1\"><gravity>false</gravity></xacro:if>");
    CHECK(found_in(element) == std::vector<finding>{{diagnostic_code::unknown_element, 2}});
    CHECK(coded(element, diagnostic_code::unknown_element, "unexpanded xacro element <xacro:if>") == 1);

    const sdf_reading attribute = read_sdf(in_sdf("<model name=\"arm\" xmlns:x=\"http://ros.org/wiki/xacro\"><link name=\"base\" x:a=\"1\"/></model>"));
    CHECK(coded(attribute, diagnostic_code::unknown_attribute, "unexpanded xacro attribute 'x:a'") == 1);
}

TEST_CASE("one document with content of every kind is reported in document order", "[sdf][vocabulary]")
{
    const std::string body = "<gravty nam=\"x\"/>\n<sim:tag nam=\"x\"/>\n<nope:tag/>\n<sensor name=\"imu0\" type=\"imu\">\n<nois/></sensor>\n<gravity>true</gravity>\n"
                             "<velocity_decay typ=\"x\">\n<linaer/></velocity_decay>\n<xacro:if/>\n<self_collide>true</self_collide>\n" +
            touched("<surface>\n<bounce>\n<threshold>5</threshold></bounce>\n<frction/></surface>") + "\n<gravty/>";
    const std::vector<finding> expected{
            {diagnostic_code::unknown_element, 2},      {diagnostic_code::unbound_prefix, 4},   {diagnostic_code::unknown_element, 6},  {diagnostic_code::unsupported_element, 8},
            {diagnostic_code::unknown_attribute, 8},    {diagnostic_code::unknown_element, 9},  {diagnostic_code::unknown_element, 10}, {diagnostic_code::unsupported_element, 11},
            {diagnostic_code::unsupported_element, 13}, {diagnostic_code::unknown_element, 15}, {diagnostic_code::unknown_element, 16},
    };
    CHECK(found_in(read_link(body)) == expected);
}

TEST_CASE("unknown elements nested very deep in a sensor are named once", "[sdf][vocabulary]")
{
    constexpr std::size_t depth = 100000;
    std::string nested;
    for(std::size_t at = 0; at < depth; ++at)
        nested += "<a>";
    for(std::size_t at = 0; at < depth; ++at)
        nested += "</a>";
    CHECK(coded(read_sensor(nested), diagnostic_code::unknown_element) == 1);
}
