#include "sdf_fixture.h"

#include <catch2/catch_test_macros.hpp>

#include <string>

using meios::strictness;
using meios::diagnostic_code;

namespace
{

constexpr strictness settings[] = {strictness::fail, strictness::warn, strictness::skip};

std::string weighing(const std::string &mass, const std::string &attributes = {})
{
    return in_link("\n<inertial>\n<mass" + attributes + '>' + mass + "</mass>" + whole_inertial.substr(whole_inertial.find("<inertia>")));
}

sdf_reading read_at(strictness strict, const std::string &text)
{
    sdf_setup setup;
    setup.strict = strict;
    return read_sdf(text, setup);
}

void check_mass(const sdf_reading &out, double mass)
{
    REQUIRE(out.sink.links.size() == 1);
    REQUIRE(out.sink.links.front().body);
    CHECK(out.sink.links.front().body->mass == mass);
}

}

TEST_CASE("a value is all the text of its element without the space around it", "[sdf][value]")
{
    for(const char *text : {"2", " +2.0 ", "2e0", "\n\t2.\n", "<![CDATA[2]]>", "<![CDATA[ ]]>2", "2<!-- kg -->", "<!-- kg -->2", " <!-- kg --> 2 <!-- about --> ", "&#50;"})
    {
        CAPTURE(text);
        const sdf_reading out = read_sdf(weighing(text));
        CHECK(out.records.empty());
        check_mass(out, 2.0);
    }
    check_mass(read_sdf(weighing("1<![CDATA[2]]>.5")), 12.5);
}

TEST_CASE("a value that cannot be read refuses the document at every setting", "[sdf][value]")
{
    for(const char *text : {"abc", "2 kg", "2,5", "0x2", "nan", "-inf", "1e999", "++2", "&#160;2"})
        for(const strictness strict : settings)
        {
            CAPTURE(text);
            const sdf_reading out = read_at(strict, weighing(text));
            CHECK(out.errors == 1);
            REQUIRE(out.records.size() == 1);
            CHECK(out.records.front().loc.line == 3);
            CHECK(out.sink.calls.empty());
            CHECK_FALSE(parsed_whole(out));
        }
}

TEST_CASE("the pieces of a value a comment splits are read as one only at a lowered setting", "[sdf][value]")
{
    const std::string text    = weighing("1<!-- c -->2");
    const sdf_reading refused = read_at(strictness::fail, text);
    CHECK(refused.errors == 1);
    CHECK(coded(refused, diagnostic_code::comment_interrupting, "<mass>") == 1);
    CHECK(refused.sink.calls.empty());
    for(const strictness strict : {strictness::warn, strictness::skip})
    {
        const sdf_reading out = read_at(strict, text);
        CHECK(out.errors == 0);
        CHECK(coded(out, diagnostic_code::comment_interrupting, "<mass>") == (strict == strictness::warn ? 1 : 0));
        CHECK_FALSE(parsed_whole(out));
        check_mass(out, 12.0);
    }
}

TEST_CASE("the pieces of a value something else splits are not joined to another number", "[sdf][value]")
{
    for(const char *text : {"1<sim:note/>2", "1<sim:note/><![CDATA[2]]>", "1<?note?>2"})
        for(const strictness strict : settings)
        {
            CAPTURE(text);
            const sdf_reading out = read_at(strict, weighing(text));
            CHECK(out.sink.calls.empty());
            CHECK(coded(out, diagnostic_code::invalid_number, "<mass>") == 1);
        }
    for(const char *text : {"<sim:note/>2", "2<sim:note/>", " <sim:note/> 2 <sim:note/> ", "<?note?>2"})
    {
        CAPTURE(text);
        check_mass(read_sdf(weighing(text)), 2.0);
    }
}

TEST_CASE("a plugin taken out of a value does not join what stood around it", "[sdf][value]")
{
    sdf_setup setup;
    setup.plugins         = meios::plugin_policy::drop;
    const sdf_reading out = read_sdf(weighing("1<plugin name=\"p\" filename=\"p.so\"/>2"), setup);
    CHECK(coded(out, diagnostic_code::plugin_dropped) == 1);
    CHECK(coded(out, diagnostic_code::invalid_number, "<mass>") == 1);
    CHECK(out.sink.calls.empty());
}

TEST_CASE("a foreign attribute of a value arrives beside it", "[sdf][value]")
{
    const sdf_reading out = read_sdf(weighing("2", " sim:source=\"cad\""));
    CHECK(out.records.empty());
    check_mass(out, 2.0);
    CHECK(placed(out) == std::vector<std::string>{"source @ inertial:base:0:mass"});
}
