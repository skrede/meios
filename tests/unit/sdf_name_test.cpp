#include "sdf_fixture.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstdint>

using meios::diagnostic_code;

namespace
{

std::string shape(const std::string &kind, const std::string &attributes)
{
    return "<" + kind + attributes + ">" + whole_geometry + "</" + kind + ">";
}

std::string named(const std::string &kind, const std::string &name)
{
    const std::string attributes = " name=\"" + name + '"';
    return kind == "sensor" ? "<sensor" + attributes + " type=\"imu\"/>" : shape(kind, attributes);
}

// The element of the kind begins on line 2.
std::string holding(const std::string &kind, const std::string &attributes)
{
    if(kind == "model")
        return in_sdf("\n<model" + attributes + "><link name=\"base\"/></model>");
    if(kind == "link")
        return in_model("\n<link" + attributes + "/>");
    if(kind == "sensor")
        return in_link("\n<sensor type=\"imu\"" + attributes + "/>");
    return in_link("\n" + shape(kind, attributes));
}

void check_refused(const std::string &text, diagnostic_code code, const std::string &naming)
{
    for(const meios::strictness strict : {meios::strictness::fail, meios::strictness::warn, meios::strictness::skip})
    {
        CAPTURE(text);
        sdf_setup setup;
        setup.strict          = strict;
        const sdf_reading out = read_sdf(text, setup);
        CHECK(out.sink.calls.empty());
        CHECK(out.errors == 1);
        CHECK(coded(out, code, naming) == 1);
        REQUIRE(out.records.size() == 1);
        CHECK(out.records.front().loc.line == 2);
    }
}

void check_silent(const std::string &text)
{
    CAPTURE(text);
    const sdf_reading out = read_sdf(text);
    CHECK(out.records.empty());
    CHECK_FALSE(out.sink.links.empty());
}

}

TEST_CASE("an absent, an empty and a blank name refuse at the element", "[sdf][name]")
{
    for(const char *kind : {"model", "link", "visual", "collision", "sensor"})
        for(const char *attributes : {"", " name=\"\"", " name=\" \t \""})
            check_refused(holding(kind, attributes), diagnostic_code::empty_name, '<' + std::string(kind) + "> carries no name");
}

TEST_CASE("a name used twice among siblings of one kind refuses at the second one", "[sdf][name]")
{
    check_refused(in_model("<link name=\"base\"/>\n<link name=\"base\"/>"), diagnostic_code::duplicate_name, "link name 'base' is declared twice");
    for(const std::string kind : {"visual", "collision", "sensor"})
        check_refused(in_link(named(kind, "a") + "\n" + named(kind, "a")), diagnostic_code::duplicate_name, kind + " name 'a' is declared twice");
}

TEST_CASE("one name may stand in two kinds, in two links and in another letter case", "[sdf][name]")
{
    check_silent(in_model("<link name=\"arm\">" + named("visual", "arm") + named("collision", "arm") + named("sensor", "arm") + "</link>"));
    check_silent(in_model("<link name=\"a\">" + named("visual", "x") + "</link><link name=\"A\">" + named("visual", "x") + "</link>"));
    check_silent(in_link(named("sensor", "a") + named("sensor", "A") + named("sensor", "a ")));
}

TEST_CASE("a sensor without a type refuses at the sensor", "[sdf][name]")
{
    for(const char *attributes : {"", " type=\"\"", " type=\" \""})
        check_refused(in_link("\n<sensor name=\"imu0\"" + std::string(attributes) + "/>"), diagnostic_code::missing_required_field, "<sensor name='imu0'>");
}

TEST_CASE("a fault in a name does not hide what the element holds", "[sdf][name]")
{
    const std::string links = "<link>\n" + shape("visual", "") + "</link>\n<link name=\"base\"/>\n<link name=\"base\">\n<sensor/></link>";
    const sdf_reading out   = read_sdf(in_model("\n" + links));
    std::vector<std::int32_t> lines;
    for(const meios::captured_diagnostic &one : out.records)
        lines.push_back(one.loc.line);
    CHECK(lines == std::vector<std::int32_t>{2, 3, 5, 6, 6});
    CHECK(coded(out, diagnostic_code::empty_name) == 3);
    CHECK(coded(out, diagnostic_code::missing_required_field) == 1);
    CHECK(out.sink.calls.empty());
}
