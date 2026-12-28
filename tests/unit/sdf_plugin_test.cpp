#include "sdf_fixture.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>

using meios::diagnostic_code;

namespace
{

const std::string plugin = "\n<plugin name=\"drive\" filename=\"libdrive.so\"><gain>2</gain></plugin>";

std::string lit(const std::string &body)
{
    return in_sdf("<light name=\"lamp\" type=\"point\">" + body + "</light><model name=\"arm\"><link name=\"base\"/></model>");
}

std::string sensed(const std::string &body)
{
    return in_link("<sensor name=\"imu0\" type=\"imu\">" + body + "</sensor>");
}

// The plugin stands on line 2, in an element the reader reads or hands over as written.
std::vector<std::string> holding(const std::string &body)
{
    return {
            in_model(body + "<link name=\"base\"/>"),
            in_link(body),
            in_link("<visual name=\"shell\">" + whole_geometry + body + "</visual>"),
            sensed(body),
            sensed("<imu>" + body + "</imu>"),
            in_sdf(body + "<model name=\"arm\"><link name=\"base\"/></model>"),
    };
}

sdf_reading read_dropping(const std::string &text)
{
    sdf_setup setup;
    setup.plugins = meios::plugin_policy::drop;
    return read_sdf(text, setup);
}

std::string nested(std::size_t depth)
{
    std::string text;
    for(std::size_t at = 0; at < depth; ++at)
        text += "<plugin name=\"p\">";
    for(std::size_t at = 0; at < depth; ++at)
        text += "</plugin>";
    return text;
}

}

TEST_CASE("a plugin refuses wherever it stands and whatever the validity setting", "[sdf][plugin]")
{
    for(const std::string &text : holding(plugin))
        for(const meios::strictness strict : {meios::strictness::fail, meios::strictness::warn, meios::strictness::skip})
        {
            CAPTURE(text);
            sdf_setup setup;
            setup.strict          = strict;
            const sdf_reading out = read_sdf(text, setup);
            CHECK(out.sink.calls.empty());
            CHECK_FALSE(parsed_whole(out));
            REQUIRE(out.records.size() == 1);
            CHECK(out.errors == 1);
            CHECK(coded(out, diagnostic_code::plugin_refused, "<plugin name='drive'>") == 1);
            CHECK(out.records.front().loc.line == 2);
        }
}

TEST_CASE("a plugin the caller lets go is dropped with one warning and no claim", "[sdf][plugin]")
{
    for(const std::string &text : holding(plugin))
    {
        CAPTURE(text);
        const sdf_reading out = read_dropping(text);
        const bool sensor     = text.find("<sensor") != std::string::npos;
        CHECK(out.sink.calls ==
              (sensor ? std::vector<std::string>{"robot arm", "link base", "extension sensor", "finish"} : std::vector<std::string>{"robot arm", "link base", "finish"}));
        CHECK(out.claims == meios::all_claims);
        REQUIRE(out.records.size() == 1);
        CHECK(out.errors == 0);
        CHECK(coded(out, diagnostic_code::plugin_dropped, "<plugin name='drive'>") == 1);
        CHECK(out.records.front().loc.line == 2);
    }
}

TEST_CASE("a plugin in an unmodeled element is named after the element", "[sdf][plugin]")
{
    const sdf_reading dropped = read_dropping(lit(plugin));
    REQUIRE(dropped.records.size() == 2);
    CHECK(dropped.records[0].code == diagnostic_code::unsupported_element);
    CHECK(dropped.records[1].code == diagnostic_code::plugin_dropped);
    CHECK(dropped.records[1].loc.line == 2);
    CHECK_FALSE(parsed_whole(dropped));
    CHECK(dropped.sink.links.size() == 1);

    const sdf_reading refused = read_sdf(lit(plugin));
    CHECK(coded(refused, diagnostic_code::plugin_refused) == 1);
    CHECK(refused.sink.calls.empty());
}

TEST_CASE("each plugin of its own is dropped, and what stands beside it is read", "[sdf][plugin]")
{
    const sdf_reading out =
            read_dropping(in_model("\n<plugin name=\"a\"/><plugin name=\"b\"/>\n<link name=\"base\"/>\n<plugin name=\"c\"/><gravty/><link name=\"tip\"/><plugin name=\"d\"/>"));
    CHECK(coded(out, diagnostic_code::plugin_dropped) == 4);
    CHECK(coded(out, diagnostic_code::unknown_element, "<gravty>") == 1);
    CHECK(out.records.size() == 5);
    REQUIRE(out.sink.links.size() == 2);
    CHECK(out.sink.links[0].origin_loc->line == 3);
    CHECK(out.sink.links[1].origin_loc->line == 4);
}

TEST_CASE("dropping a plugin lowers no other refusal", "[sdf][plugin]")
{
    const sdf_reading out = read_dropping(in_link("<plugin name=\"a\"/><kinematic>true</kinematic>\n<gravity/><plugin name=\"b\"/><gravity/>"));
    CHECK(coded(out, diagnostic_code::plugin_dropped) == 2);
    CHECK(coded(out, diagnostic_code::unsupported_construct) == 2);
    CHECK(out.sink.calls.empty());
}

TEST_CASE("a plugin of another namespace or inside foreign and unknown content is no plugin of the format", "[sdf][plugin]")
{
    CHECK(read_sdf(in_link("<sim:plugin/><sim:tag><plugin/></sim:tag>")).records.empty());
    const sdf_reading unknown = read_sdf(in_link("<gravty><plugin/></gravty>"));
    CHECK(unknown.records.size() == 1);
    CHECK(coded(unknown, diagnostic_code::unknown_element) == 1);
}

TEST_CASE("a plugin that holds plugins is dropped as one, however deep", "[sdf][plugin]")
{
    for(const std::size_t depth : {std::size_t{2}, std::size_t{100000}})
        for(const std::string &text : {in_link(nested(depth)), sensed(nested(depth))})
        {
            const sdf_reading out = read_dropping(text);
            CHECK(out.records.size() == 1);
            CHECK(coded(out, diagnostic_code::plugin_dropped) == 1);
            CHECK(out.sink.links.size() == 1);
        }
}
