#include "sdf_fixture.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

using meios::strictness;
using meios::diagnostic_code;

namespace
{

constexpr strictness settings[] = {strictness::fail, strictness::warn, strictness::skip};

const std::vector<std::string> separators = {"<sim:note/>", "<note/>", "<?note?>", "<?note 3?>", "<plugin name=\"p\"/>"};

struct split_value
{
    diagnostic_code code;
    std::string before;
    std::string first;
    std::string second;
    std::string after;
};

const std::vector<split_value> values = {
        {diagnostic_code::invalid_number, "<inertial><mass>", "1", "2", "</mass>" + whole_inertial.substr(whole_inertial.find("<inertia>"))},
        {diagnostic_code::invalid_number, "<visual name=\"v\"><geometry><sphere><radius>", "1", "2", "</radius></sphere></geometry></visual>"},
        {diagnostic_code::invalid_number, "<visual name=\"v\"><geometry><mesh><uri>a.stl</uri><scale>", "1 1", " 1", "</scale></mesh></geometry></visual>"},
        {diagnostic_code::malformed_asset_uri, "<visual name=\"v\"><geometry><mesh><uri>", "a", ".stl", "</uri></mesh></geometry></visual>"},
        {diagnostic_code::invalid_number, "<visual name=\"v\">" + whole_geometry + "<material><diffuse>", "1 0", " 0", "</diffuse></material></visual>"},
        {diagnostic_code::invalid_number, "<collision name=\"c\">" + whole_geometry + "<surface><friction><ode><mu>", "1", "2", "</mu></ode></friction></surface></collision>"},
        {diagnostic_code::invalid_number, "<collision name=\"c\">" + whole_geometry + "<surface><friction><bullet><fdir1>", "1 0", " 0",
         "</fdir1></bullet></friction></surface></collision>"},
        {diagnostic_code::malformed_pose, "<pose>", "0 0 0", " 0 0 0", "</pose>"},
};

std::string cdata(const std::string &text)
{
    return "<![CDATA[" + text + "]]>";
}

// The two pieces as plain text and as CDATA, in every pairing.
std::vector<std::string> split_by(const std::string &separator, const std::string &first, const std::string &second)
{
    return {first + separator + second, first + separator + cdata(second), cdata(first) + separator + second, cdata(first) + separator + cdata(second)};
}

sdf_reading read_dropping(const std::string &text, strictness strict = strictness::fail)
{
    sdf_setup setup;
    setup.strict  = strict;
    setup.plugins = meios::plugin_policy::drop;
    return read_sdf(text, setup);
}

void check_split(const split_value &value, const std::string &separator, strictness strict)
{
    for(const std::string &text : split_by(separator, value.first, value.second))
    {
        CAPTURE(value.before, text);
        const sdf_reading out = read_dropping(in_link(value.before + text + value.after), strict);
        CHECK(out.errors == 1);
        CHECK(coded(out, value.code) == 1);
        CHECK(out.sink.calls.empty());
    }
}

}

TEST_CASE("whatever splits a value refuses it, in plain text and in CDATA, at every setting", "[sdf][pieces]")
{
    for(const split_value &value : values)
        for(const std::string &separator : separators)
            for(const strictness strict : settings)
                check_split(value, separator, strict);
}

TEST_CASE("a comment beside what splits a value does not hide it at a lowered setting", "[sdf][pieces]")
{
    for(const split_value &value : values)
        for(const std::string &separator : separators)
            for(const strictness strict : {strictness::warn, strictness::skip})
            {
                check_split(value, separator + "<!-- c -->", strict);
                check_split(value, "<!-- c -->" + separator, strict);
            }
}

TEST_CASE("text and CDATA with nothing between them are one value", "[sdf][pieces]")
{
    for(const split_value &value : values)
        for(const std::string &text : split_by("", value.first, value.second))
        {
            CAPTURE(value.before, text);
            const sdf_reading out = read_sdf(in_link(value.before + text + value.after));
            CHECK(out.errors == 0);
            CHECK(coded(out, value.code) == 0);
            CHECK(out.sink.links.size() == 1);
        }
}

TEST_CASE("a truth value in pieces does not read as false", "[sdf][pieces]")
{
    for(const std::string &separator : separators)
        for(const std::string &text : split_by(separator, "fal", "se"))
            for(const strictness strict : settings)
            {
                CAPTURE(text);
                const sdf_reading fixed = read_dropping(in_model("<static>" + text + "</static><link name=\"base\"/>"), strict);
                CHECK(coded(fixed, diagnostic_code::unsupported_construct, "<static>") == 1);
                CHECK(fixed.sink.calls.empty());
                const sdf_reading held = read_dropping(in_link("<kinematic>" + text + "</kinematic>"), strict);
                CHECK(coded(held, diagnostic_code::unsupported_construct, "<kinematic>") == 1);
                CHECK(held.sink.calls.empty());
            }
}

TEST_CASE("a default in pieces is not silent", "[sdf][pieces]")
{
    for(const std::string &separator : separators)
        for(const std::string &text : split_by(separator, "tr", "ue"))
        {
            CAPTURE(text);
            const sdf_reading out = read_dropping(in_link("<gravity>" + text + "</gravity>"));
            CHECK(coded(out, diagnostic_code::unsupported_element, "<gravity>") == 1);
            CHECK_FALSE(parsed_whole(out));
            CHECK(out.sink.extensions.size() == 1);
        }
}

TEST_CASE("a processing instruction outside a value says nothing", "[sdf][pieces]")
{
    const sdf_reading out = read_sdf("<?xml version=\"1.0\"?><?note?>" + in_link("<?note 3?><pose><?note?>0 0 0 0 0 0<?note?></pose>" + whole_inertial) + "<?note?>");
    CHECK(out.records.empty());
    CHECK(out.claims == meios::all_claims);
    CHECK(out.sink.links.size() == 1);
}

TEST_CASE("an XML declaration inside an element is malformed XML", "[sdf][pieces]")
{
    for(const std::string &text : split_by("<?xml version=\"1.0\"?>", "1", "2"))
        for(const strictness strict : settings)
        {
            CAPTURE(text);
            const sdf_reading out = read_dropping(in_link(values.front().before + text + values.front().after), strict);
            CHECK(out.records.size() == 1);
            CHECK(coded(out, diagnostic_code::xml_parse_error) == 1);
            CHECK(out.sink.calls.empty());
        }
}
