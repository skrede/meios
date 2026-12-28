#include "sdf_tree.h"
#include "sdf_fixture.h"

#include <meios/urdf.h>
#include <meios/xacro.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstdint>
#include <utility>

using meios::diagnostic_code;

namespace
{

// The records of the URDF reader for one link, read as the SDF fixture reads.
std::vector<meios::captured_diagnostic> read_urdf_link(const std::string &link)
{
    meios::log_sink silent;
    meios::capturing_log_sink log(silent);
    meios::source_stack sources;
    meios::core_evaluator eval;
    meios::parse_context context{sources, eval, log, meios::missing_asset::warn, meios::topology_policy::warn, meios::material_policy::warn, meios::strictness::fail, "inline.urdf"};
    sdf_recorder sink;
    meios::basic_parser<meios::urdf_reader> parser(context);
    parser.parse("<robot name=\"arm\">" + link + "</robot>", sink);
    return log.records();
}

std::vector<diagnostic_code> codes(const std::vector<meios::captured_diagnostic> &records)
{
    std::vector<diagnostic_code> out;
    for(const meios::captured_diagnostic &one : records)
        out.push_back(one.code);
    return out;
}

std::string lit(const std::string &attributes, const std::string &body = {})
{
    return "<light name=\"__default__\" type=\"point\"" + attributes + '>' + body + "</light><model name=\"arm\"><link name=\"base\"/></model>";
}

void check_only(const sdf_reading &out, diagnostic_code code, const std::string &naming)
{
    CHECK(out.records.size() == 1);
    CHECK(coded(out, code, naming) == 1);
    CHECK(out.sink.links.size() == 1);
}

// The fault stands on an element in a sensor and in an unmodeled element, or inside it. Neither tree shows it.
void check_left_out(const std::string &attribute, const std::string &element, diagnostic_code code)
{
    CAPTURE(attribute, element);
    const sdf_reading sensor = read_sdf(in_link("<sensor name=\"s\" type=\"imu\"><imu" + attribute + ">" + element + "</imu><topic>t</topic></sensor>"));
    CHECK(sensor.records.size() == 1);
    CHECK(coded(sensor, code) == 1);
    REQUIRE(sensor.sink.extensions.size() == 1);
    CHECK(written(sensor.sink.extensions.front()) == "sensor name='s' type='imu' (imu) (topic \"t\")");

    const sdf_reading unread = read_sdf(in_link("<velocity_decay" + attribute + ">" + element + "<linear>1</linear></velocity_decay>"));
    CHECK(unread.records.size() == 2);
    CHECK(coded(unread, diagnostic_code::unsupported_element, "is delivered as an extension") == 1);
    CHECK(coded(unread, code) == 1);
    REQUIRE(unread.sink.extensions.size() == 1);
    CHECK(written(unread.sink.extensions.front()) == "velocity_decay (linear \"1\")");
}

}

TEST_CASE("a default namespace on an element of the format is ignored with a word", "[sdf][namespace]")
{
    const std::string plain = "<model name=\"arm\"><link name=\"base\">" + whole_inertial + "</link></model>";
    const sdf_reading root  = read_sdf("<sdf version=\"1.12\" xmlns=\"urn:x\">" + plain + "</sdf>");
    check_only(root, diagnostic_code::extension_ignored, "on <sdf>");
    CHECK(root.claims == meios::all_claims);
    CHECK(root.sink.calls == read_sdf(in_sdf(plain)).sink.calls);

    const sdf_reading link = read_sdf(in_model("<link name=\"base\" xmlns=\"urn:x\"><inertial xmlns=\"\">" + whole_inertial.substr(std::string("<inertial>").size()) + "</link>"));
    check_only(link, diagnostic_code::extension_ignored, "\"urn:x\" on <link name='base'>");
    CHECK(link.claims == meios::all_claims);

    check_only(read_sdf(in_link("<sensor name=\"imu0\" type=\"imu\" xmlns=\"urn:x\"><imu/></sensor>")), diagnostic_code::extension_ignored, "<sensor");
    check_only(read_sdf(in_sdf(lit(" xmlns=\"urn:x\""))), diagnostic_code::extension_ignored, "<light");
}

TEST_CASE("a default namespace inside an unmodeled element is ignored with a word", "[sdf][namespace]")
{
    check_only(read_sdf(in_link("<velocity_decay xmlns=\"urn:x\"><linear>0</linear></velocity_decay>")), diagnostic_code::extension_ignored, "<velocity_decay>");
    check_only(read_sdf(in_link("<velocity_decay><linear xmlns=\"urn:x\">0</linear></velocity_decay>")), diagnostic_code::extension_ignored, "<linear>");
    check_only(read_sdf(in_link("<sensor name=\"imu0\" type=\"imu\"><imu xmlns=\"urn:x\"/></sensor>")), diagnostic_code::extension_ignored, "<imu>");

    const sdf_reading both = read_sdf(in_link("<velocity_decay xmlns=\"urn:x\"><linear>1</linear></velocity_decay>"));
    CHECK(codes(both.records) == std::vector<diagnostic_code>{diagnostic_code::unsupported_element, diagnostic_code::extension_ignored});
}

TEST_CASE("an ignored default namespace leaves the attributes after it at their places", "[sdf][namespace]")
{
    const std::string text = in_model("<link xmlns=\"urn:x\" name=\"base\" nam=\"y\"/>");
    const sdf_reading out  = read_sdf(text);
    REQUIRE(out.records.size() == 2);
    CHECK(out.records[1].code == diagnostic_code::unknown_attribute);
    CHECK(out.records[1].loc.column == static_cast<std::int32_t>(text.find("y\"/>") + 1));
}

TEST_CASE("an unbound prefix and an illegal declaration are named once", "[sdf][namespace]")
{
    check_only(read_sdf(in_link("<nope:x/>")), diagnostic_code::unbound_prefix, "<nope:x> under <link>: its prefix is not bound");
    check_only(read_sdf(in_model("<link name=\"base\" xmlns:p=\"\"/>")), diagnostic_code::unbound_prefix, "'xmlns:p' on <link name='base'>");
    check_only(read_sdf(in_model("<link name=\"base\" nope:x=\"1\"/>")), diagnostic_code::unbound_prefix, "attribute 'nope:x' on <link name='base'>: its prefix is not bound");
}

TEST_CASE("a name or a declaration the capture leaves out of a tree is named once, and the rest arrives", "[sdf][namespace]")
{
    const std::string times = "\xC3\x97n";
    const std::string xacro = "http://ros.org/wiki/xacro";
    const std::string xmlns = "http://www.w3.org/2000/xmlns/";
    const std::vector<std::pair<diagnostic_code, std::string>> elements{
            {diagnostic_code::unbound_prefix, "<nope:x/>"},
            {diagnostic_code::unbound_prefix, "<a:b:c/>"},
            {diagnostic_code::unbound_prefix, "<" + times + "/>"},
            {diagnostic_code::unknown_element, "<xacro:if/>"},
            {diagnostic_code::unknown_element, "<nois xmlns=\"" + xacro + "\"/>"},
    };
    for(const auto &[code, fault] : elements)
        check_left_out("", fault, code);
    const std::vector<std::pair<diagnostic_code, std::string>> attributes{
            {diagnostic_code::unbound_prefix, " nope:x=\"1\""},     {diagnostic_code::unbound_prefix, " a:b:c=\"1\""},  {diagnostic_code::unbound_prefix, ' ' + times + "=\"1\""},
            {diagnostic_code::unknown_attribute, " xacro:a=\"1\""}, {diagnostic_code::unbound_prefix, " xmlns:p=\"\""}, {diagnostic_code::unbound_prefix, " xmlns:p=\"" + xmlns + "\""},
    };
    for(const auto &[code, fault] : attributes)
        check_left_out(fault, "", code);

    // An illegal declaration that leaves its own element without a name is two faults.
    const sdf_reading both = read_sdf(in_link("<sensor name=\"s\" type=\"imu\"><nois xmlns=\"" + xmlns + "\"/></sensor>"));
    CHECK(both.records.size() == 2);
    CHECK(coded(both, diagnostic_code::unbound_prefix, "ignoring declaration 'xmlns' on <nois>") == 1);
    CHECK(coded(both, diagnostic_code::unbound_prefix, "dropping element <nois>") == 1);
}

TEST_CASE("a foreign element and an unknown one keep their own default namespace", "[sdf][namespace]")
{
    CHECK(read_sdf(in_link("<sim:tag xmlns=\"urn:x\"/>")).records.empty());
    check_only(read_sdf(in_link("<gravty xmlns=\"urn:x\"/>")), diagnostic_code::unknown_element, "<gravty>");
}

TEST_CASE("a prefixed name on a link is judged as in URDF", "[sdf][namespace]")
{
    const std::string own = " xmlns:own=\"urn:own\"";
    for(const std::string &link : std::vector<std::string>{
                "<link name=\"base\"><nope:x/></link>",
                "<link name=\"base\" nope:x=\"1\"/>",
                "<link name=\"base\"" + own + " own:x=\"1\"><own:x/></link>",
                "<link name=\"base\"><own:x" + own + "/><own:x/></link>",
                "<link name=\"base\"" + own + "><own:x xmlns:own=\"\"/></link>",
                "<link name=\"base\" xmlns:p=\"\"><p:x/></link>",
                "<link name=\"base\" xmlns:xml=\"urn:own\" xmlns:p=\"http://www.w3.org/2000/xmlns/\"/>",
                "<link name=\"base\" xmlns=\"http://www.w3.org/XML/1998/namespace\"/>",
                "<link name=\"base\"" + own + "><own:x:y/><own:/></link>",
                "<link name=\"base\" xml:lang=\"en\"><xml:x/></link>",
                "<link name=\"base\" xacro:a=\"1\"><xacro:b/></link>",
                "<link name=\"base\" xmlns:x=\"http://ros.org/wiki/xacro\" x:a=\"1\"><x:b/></link>",
        })
    {
        CAPTURE(link);
        CHECK(codes(read_sdf(in_model(link)).records) == codes(read_urdf_link(link)));
    }
}
