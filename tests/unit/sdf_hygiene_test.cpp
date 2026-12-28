#include "sdf_fixture.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>

using meios::strictness;
using meios::diagnostic_code;

namespace
{

struct fault
{
    diagnostic_code code;
    std::string text;
    std::int32_t line;
};

// The link stands on line 3 and the root ends on line 4.
std::string lined(const std::string &link, const std::string &after = {}, const std::string &version = "1.12")
{
    return "<sdf version=\"" + version + "\" xmlns:sim=\"urn:sim\">\n<model name=\"arm\">\n" + link + "\n</model></sdf>" + after;
}

std::string posed(const std::string &pose)
{
    return "<link name=\"base\"><pose>" + pose + "</pose></link>";
}

const std::vector<fault> &graded_faults()
{
    static const std::vector<fault> faults = {
            {diagnostic_code::duplicate_attribute, lined("<link name=\"base\" name=\"tip\"/>"), 3},
            {diagnostic_code::additional_root_element, lined("<link name=\"base\"/>", "\n<sdf version=\"1.12\"/>"), 5},
            {diagnostic_code::trailing_content, lined("<link name=\"base\"/>", " left over"), 4},
            {diagnostic_code::comment_interrupting, lined(posed("0 0 0\n<!-- turned by --> 0 0 0")), 4},
    };
    return faults;
}

sdf_reading read_at(strictness strict, const std::string &text)
{
    sdf_setup setup;
    setup.strict = strict;
    return read_sdf(text, setup);
}

std::size_t interruptions(const std::string &pose)
{
    return coded(read_sdf(lined(posed(pose))), diagnostic_code::comment_interrupting, "<pose>");
}

void check_one_record(const sdf_reading &out, const fault &one, std::size_t errors)
{
    CHECK(out.errors == errors);
    REQUIRE(out.records.size() == 1);
    CHECK(out.records.front().code == one.code);
    CHECK(out.records.front().loc.line == one.line);
    CHECK(out.records.front().loc.file == "inline.sdf");
}

}

TEST_CASE("each fault of the XML alone refuses, warns or withholds its claims as the caller asks", "[sdf][hygiene]")
{
    const std::vector<std::string> delivered{"robot arm", "link base", "finish"};
    for(const fault &one : graded_faults())
    {
        CAPTURE(one.text);
        const sdf_reading failed = read_at(strictness::fail, one.text);
        check_one_record(failed, one, 1);
        CHECK(failed.sink.calls.empty());

        const sdf_reading warned = read_at(strictness::warn, one.text);
        check_one_record(warned, one, 0);
        CHECK(warned.sink.calls == delivered);

        const sdf_reading skipped = read_at(strictness::skip, one.text);
        CHECK(skipped.records.empty());
        CHECK(skipped.sink.calls == delivered);
        CHECK(skipped.claims == (meios::all_claims & ~meios::cleared_by(one.code)));
    }
}

TEST_CASE("a comment is a fault only between two pieces of one value", "[sdf][hygiene]")
{
    for(const char *pose : {"0 0 0 0 0 0 <!-- m and rad -->", "<!-- m and rad --> 0 0 0 0 0 0", "\n<!-- m -->\n0 0 0 0 0 0\n<!-- rad -->\n", "<!-- none -->"})
    {
        CAPTURE(pose);
        CHECK(interruptions(pose) == 0);
    }
    for(const char *pose : {"0 0 0<!-- m --> 0 0 0", "0 0 0 <!-- m --> <!-- rad --> 0 0 0", "0 0<!-- m --> 0 0<!-- rad --> 0 0", "0 0 0<!-- m --><![CDATA[ 0 0 0]]>"})
    {
        CAPTURE(pose);
        CHECK(interruptions(pose) == 1);
    }
    const sdf_reading between = read_sdf(lined("<!-- one --><link name=\"base\"/><!-- two --><link name=\"tip\"/><!-- three -->", "<!-- four -->"));
    CHECK(between.records.empty());
    CHECK(between.sink.links.size() == 2);
}

TEST_CASE("faults inside the elements are reported in document order", "[sdf][hygiene]")
{
    const std::string pose  = "<pose>0 0 0<!-- m --> 0 0 0</pose>";
    const std::string links = "<link name=\"base\" name=\"base\">\n" + pose + "</link>\n<link name=\"tip\" name=\"tip\"/>";
    const sdf_reading out   = read_at(strictness::warn, lined(links));
    REQUIRE(out.records.size() == 3);
    for(std::size_t at = 0; at < out.records.size(); ++at)
        CHECK(out.records[at].loc.line == static_cast<std::int32_t>(at) + 3);
}

TEST_CASE("two attributes that are one name in a namespace refuse at every setting", "[sdf][hygiene]")
{
    const std::string text = lined("<link name=\"base\" sim:tag=\"1\" also:tag=\"2\" xmlns:also=\"urn:sim\"/>");
    for(const strictness strict : {strictness::fail, strictness::warn, strictness::skip})
    {
        const sdf_reading out = read_at(strict, text);
        check_one_record(out, {diagnostic_code::duplicate_expanded_attribute, text, 3}, 1);
        CHECK(out.sink.calls.empty());
    }
}

TEST_CASE("a setting that admits a fault of the XML admits no other version", "[sdf][hygiene]")
{
    const std::string text   = lined("<link name=\"base\" name=\"tip\"/>", {}, "1.7");
    const sdf_reading warned = read_at(strictness::warn, text);
    REQUIRE(warned.records.size() == 2);
    CHECK(warned.records[0].code == diagnostic_code::duplicate_attribute);
    CHECK(warned.records[1].code == diagnostic_code::unsupported_version);
    CHECK(warned.errors == 1);
    CHECK(warned.sink.calls.empty());

    const sdf_reading skipped = read_at(strictness::skip, text);
    CHECK(skipped.errors == 1);
    CHECK(coded(skipped, diagnostic_code::unsupported_version) == 1);
    CHECK(skipped.sink.calls.empty());
}

TEST_CASE("a second read grades by the caller's setting again", "[sdf][hygiene]")
{
    sdf_setup setup;
    setup.strict = strictness::warn;
    sdf_session session(setup);
    for(const fault &one : graded_faults())
    {
        CAPTURE(one.text);
        const sdf_reading out = session.read(one.text);
        check_one_record(out, one, 0);
        CHECK(out.sink.links.size() == 1);
    }
}

TEST_CASE("a document nested very deep is judged without exhausting the stack", "[sdf][hygiene]")
{
    constexpr std::size_t depth = 100000;
    std::string nested;
    for(std::size_t at = 0; at < depth; ++at)
        nested += "<sim:a>";
    nested += "0<!-- c -->0";
    for(std::size_t at = 0; at < depth; ++at)
        nested += "</sim:a>";
    const sdf_reading out = read_at(strictness::warn, in_model("<link name=\"base\"/>" + nested));
    CHECK(out.errors == 0);
    CHECK(coded(out, diagnostic_code::comment_interrupting) == 1);
    CHECK(out.sink.links.size() == 1);
}
