#include "sdf_tree.h"
#include "sdf_fixture.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>

using meios::diagnostic_code;

namespace
{

std::vector<std::string> arrived(const sdf_reading &out)
{
    std::vector<std::string> all;
    for(const meios::extension &item : out.sink.extensions)
        all.push_back(written(item));
    return all;
}

std::string optimized(const std::string &name, const std::string &method)
{
    return "<visual name=\"" + name + "\"><geometry><mesh optimization=\"" + method + "\"><uri>model://arm/a.stl</uri></mesh></geometry></visual>";
}

const std::string marked_mass = "<inertial><mass sim:source=\"cad\">" + whole_inertial.substr(std::string("<inertial><mass>").size());

}

TEST_CASE("an unmodeled element arrives whole and a default written out does not", "[sdf][extension]")
{
    const sdf_reading out = read_sdf(in_link("<gravity>false</gravity><velocity_decay><linear>0</linear><angular>0.1</angular></velocity_decay><must_be_base_link>false</must_be_base_link>"));
    CHECK(arrived(out) == std::vector<std::string>{"gravity \"false\"", "velocity_decay (linear \"0\") (angular \"0.1\")"});
    CHECK(coded(out, diagnostic_code::unsupported_element, "is delivered as an extension") == 2);
    CHECK(out.records.size() == 2);
    CHECK(read_sdf(in_link("<gravity>true</gravity>")).sink.extensions.empty());
}

TEST_CASE("foreign content arrives with its namespace and without a word", "[sdf][extension]")
{
    const sdf_reading out = read_sdf(in_link("<sim:tag a=\"1\" sim:b=\"2\">text<sim:c xmlns=\"urn:y\"><d/></sim:c></sim:tag><own:e xmlns:own=\"urn:own\"/>" + marked_mass));
    CHECK(out.records.empty());
    CHECK(out.claims == meios::all_claims);
    CHECK(arrived(out) == std::vector<std::string>{"{urn:sim}tag a='1' {urn:sim}b='2' \"text\" ({urn:sim}c ({urn:y}d))", "{urn:own}e", "{urn:sim}source \"cad\""});
}

TEST_CASE("an unmodeled attribute arrives as one, with an empty namespace and its place", "[sdf][extension]")
{
    const std::string text = in_link("\n" + optimized("shell", "convex_hull") + optimized("grip", "convex_decomposition"));
    const sdf_reading out  = read_sdf(text);
    REQUIRE(arrived(out) == std::vector<std::string>{"optimization \"convex_hull\"", "optimization \"convex_decomposition\""});
    for(const meios::extension &item : out.sink.extensions)
        CHECK(item.kind == meios::extension_kind::attribute);
    CHECK(spot(out.sink.extensions[0].loc) == spot(text, "convex_hull"));
    CHECK(spot(out.sink.extensions[1].loc) == spot(text, "convex_decomposition"));
    CHECK(coded(out, diagnostic_code::unsupported_element, "is delivered as an extension") == 2);
}

TEST_CASE("each foreign attribute of an element arrives at its own place, the first of two alike", "[sdf][extension]")
{
    const std::string text = in_model("<link xmlns=\"urn:x\" sim:a=\"one\" name=\"base\" sim:b=\"two\" sim:a=\"three\"/>");
    sdf_setup setup;
    setup.strict          = meios::strictness::skip;
    const sdf_reading out = read_sdf(text, setup);
    REQUIRE(arrived(out) == std::vector<std::string>{"{urn:sim}a \"one\"", "{urn:sim}b \"two\""});
    CHECK(spot(out.sink.extensions[0].loc) == spot(text, "one"));
    CHECK(spot(out.sink.extensions[1].loc) == spot(text, "two"));
}

TEST_CASE("each piece of content arrives once, in document order, after the links and before the end", "[sdf][extension]")
{
    const std::string base = "<link name=\"base\" sim:one=\"1\">" + optimized("shell", "convex_hull") + "<gravity>false</gravity><sim:two><gravity>false</gravity><sim:in/></sim:two>" +
            marked_mass + "<velocity_decay sim:in=\"1\"><sim:in/><linaer/></velocity_decay><sensor name=\"s\" type=\"imu\" sim:in=\"1\"><sim:in/></sensor></link>";
    const sdf_reading out = read_sdf(in_sdf("<sim:zero/><model name=\"arm\">" + base + "<sim:three/><link name=\"tip\"/></model><light name=\"l\" type=\"spot\"/>"));
    CHECK(out.sink.calls ==
          std::vector<std::string>{"robot arm", "link base", "link tip", "extension zero", "extension one", "extension optimization", "extension gravity", "extension two",
                                   "extension source", "extension velocity_decay", "extension sensor", "extension three", "extension light", "finish"});
}

TEST_CASE("a dropped plugin is gone from an unmodeled element and the rest arrives", "[sdf][extension]")
{
    const std::string light = "<light name=\"lamp\" type=\"spot\"><diffuse>1 0 0 1</diffuse><plugin name=\"p\" filename=\"p.so\"><gain/></plugin><specular>1 1 1 1</specular></light>";
    sdf_setup setup;
    setup.plugins         = meios::plugin_policy::drop;
    const sdf_reading out = read_sdf(in_link(light), setup);
    CHECK(arrived(out) == std::vector<std::string>{"light name='lamp' type='spot' (diffuse \"1 0 0 1\") (specular \"1 1 1 1\")"});
    CHECK(coded(out, diagnostic_code::plugin_dropped) == 1);
    CHECK(coded(out, diagnostic_code::unsupported_element) == 1);
    CHECK(out.records.size() == 2);
}

TEST_CASE("a tree nested too deep is dropped whole, and nothing says that it is delivered", "[sdf][extension]")
{
    const std::string deep = nested("sim:d", 200);
    for(const std::string &body : {"<velocity_decay>" + deep + "</velocity_decay>", "<sensor name=\"s\" type=\"imu\" typ=\"x\"><nois/>" + deep + "</sensor>", deep})
    {
        CAPTURE(body);
        const sdf_reading out = read_sdf(in_link(body + "<sim:kept/>"));
        CHECK(placed(out) == std::vector<std::string>{"kept @ link:base:0:"});
        CHECK(coded(out, diagnostic_code::foreign_element_dropped) == 1);
        CHECK(parsed_whole(out) == (body == deep));
        for(const meios::captured_diagnostic &one : out.records)
            CHECK(one.message.find("delivered") == std::string::npos);
    }
}

TEST_CASE("the deepest tree that arrives is said to", "[sdf][extension]")
{
    const sdf_reading whole = read_sdf(in_link("<velocity_decay>" + nested("sim:d", 127) + "</velocity_decay>"));
    CHECK(whole.sink.extensions.size() == 1);
    CHECK(coded(whole, diagnostic_code::unsupported_element, "is delivered as an extension") == 1);
    const sdf_reading over = read_sdf(in_link("<velocity_decay>" + nested("sim:d", 128) + "</velocity_decay>"));
    CHECK(over.sink.extensions.empty());
    CHECK(coded(over, diagnostic_code::unsupported_element) == 1);
}

TEST_CASE("a refused document says nothing about trees it will not deliver", "[sdf][extension]")
{
    const sdf_reading out = read_sdf(in_link(nested("sim:d", 200) + "<sensor name=\"s\" type=\"imu\"><nope:x/></sensor><kinematic>true</kinematic>"));
    CHECK(out.records.size() == 1);
    CHECK(coded(out, diagnostic_code::unsupported_construct) == 1);
    CHECK(out.sink.calls.empty());
}

TEST_CASE("a refused document delivers nothing, also where a warning says that content is delivered", "[sdf][extension]")
{
    const sdf_reading out = read_sdf(in_link("<gravity>false</gravity><kinematic>true</kinematic>"));
    CHECK(coded(out, diagnostic_code::unsupported_element, "is delivered as an extension") == 1);
    CHECK(out.errors == 1);
    CHECK(out.sink.calls.empty());
}

TEST_CASE("a foreign element in a link and a foreign attribute on a mass arrive as they do from URDF", "[sdf][extension]")
{
    const sdf_reading out = read_sdf("<sdf version=\"1.12\" xmlns:bb8=\"urn:bb8\"><model name=\"r\"><link name=\"base_link\"><bb8:x>t</bb8:x>\n<inertial><mass\n bb8:source=\"cad\">2" +
                                     whole_inertial.substr(whole_inertial.find("</mass>")) + "</link></model></sdf>");
    CHECK(out.records.empty());
    REQUIRE(placed(out) == std::vector<std::string>{"x @ link:base_link:0:", "source @ inertial:base_link:0:mass"});
    CHECK(arrived(out) == std::vector<std::string>{"{urn:bb8}x \"t\"", "{urn:bb8}source \"cad\""});
    const meios::extension &source = out.sink.extensions[1];
    CHECK(source.kind == meios::extension_kind::attribute);
    CHECK(source.loc.line == 3);
    CHECK(source.attributes.empty());
    CHECK(source.children.empty());
}
