#include "sdf_fixture.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <string_view>

using meios::diagnostic_code;

namespace
{

constexpr std::string_view two_links = "<model name=\"arm\">\n<link name=\"base\"/>\n<link name=\"tip\"/>\n</model>";

// The root stands on line 2.
std::string rooted(const std::string &attributes)
{
    return "<?xml version=\"1.0\"?>\n<sdf" + attributes + ">\n" + std::string(two_links) + "</sdf>";
}

std::string declaring(const std::string &version)
{
    return rooted(" version=\"" + version + '"');
}

void check_refused(const sdf_reading &out, diagnostic_code code, std::int32_t line)
{
    CHECK(out.sink.calls.empty());
    CHECK(out.errors == 1);
    REQUIRE(out.records.size() == 1);
    CHECK(out.records.front().code == code);
    CHECK(out.records.front().loc.line == line);
    CHECK(out.records.front().loc.file == "inline.sdf");
    CHECK_FALSE(meios::has(out.claims, meios::completeness::parsed));
}

void check_version_refused(const std::string &text, std::string_view declared, std::string_view advice)
{
    const sdf_reading out = read_sdf(text);
    check_refused(out, diagnostic_code::unsupported_version, 2);
    CHECK(coded(out, diagnostic_code::unsupported_version, declared) == 1);
    CHECK(coded(out, diagnostic_code::unsupported_version, "1.8 to 1.12") == 1);
    CHECK(coded(out, diagnostic_code::unsupported_version, advice) == 1);
    CHECK(coded(out, diagnostic_code::unsupported_version, "gz sdf -p") == (advice == "gz sdf -p FILE" ? 1 : 0));
}

}

TEST_CASE("the names of a model and its links reach the sink in document order", "[sdf]")
{
    const sdf_reading out = read_sdf(declaring("1.12"));
    CHECK(out.sink.calls == std::vector<std::string>{"robot arm", "link base", "link tip", "finish"});
    CHECK(out.records.empty());
    CHECK(out.claims == meios::all_claims);
    REQUIRE(out.sink.robots.size() == 1);
    CHECK_FALSE(out.sink.robots.front().version);
    std::int32_t line = 4;
    for(const meios::link<double> &link : out.sink.links)
    {
        CAPTURE(link.name);
        CHECK_FALSE(link.body);
        CHECK(link.visuals.empty());
        CHECK(link.collisions.empty());
        REQUIRE(link.origin_loc);
        CHECK(link.origin_loc->line == line++);
        CHECK(link.origin_loc->file == "inline.sdf");
    }
}

TEST_CASE("a document without a model or a model without a link is refused", "[sdf]")
{
    check_refused(read_sdf("\n<sdf version=\"1.12\"/>"), diagnostic_code::missing_required_field, 2);
    check_refused(read_sdf("<sdf version=\"1.12\">\n<model name=\"arm\"/></sdf>"), diagnostic_code::no_links, 2);
}

TEST_CASE("the five versions from 1.8 to 1.12 are read", "[sdf][version]")
{
    for(const char *version : {"1.8", "1.9", "1.10", "1.11", "1.12"})
    {
        CAPTURE(version);
        const sdf_reading out = read_sdf(declaring(version));
        CHECK(out.records.empty());
        CHECK(out.sink.links.size() == 2);
    }
}

TEST_CASE("an older version is refused with the range and the way to convert", "[sdf][version]")
{
    for(const char *version : {"1.2", "1.3", "1.4", "1.5", "1.6", "1.7"})
    {
        CAPTURE(version);
        check_version_refused(declaring(version), '\'' + std::string(version) + '\'', "gz sdf -p FILE");
    }
}

TEST_CASE("a version nothing converts is refused without the way to convert", "[sdf][version]")
{
    for(const char *version : {"1.0", "1.1", "1.13", "1.80", "2.0", "abc", " 1.12", "1.12 ", " 1.7"})
    {
        CAPTURE(version);
        check_version_refused(declaring(version), '\'' + std::string(version) + '\'', "not supported, and no conversion applies");
    }
}

TEST_CASE("a missing or empty version is refused as one its author has to state", "[sdf][version]")
{
    check_version_refused(rooted(""), "no version", "the author of the file has to state its version");
    check_version_refused(declaring(""), "no version", "the author of the file has to state its version");
}

TEST_CASE("a root other than sdf is refused by the name it has", "[sdf]")
{
    const sdf_reading robot = read_sdf("\n<robot name=\"arm\"><link name=\"base\"/></robot>");
    check_refused(robot, diagnostic_code::unexpected_root, 2);
    CHECK(coded(robot, diagnostic_code::unexpected_root, "<robot>") == 1);
    check_refused(read_sdf("<s:sdf version=\"1.12\" xmlns:s=\"urn:s\"/>"), diagnostic_code::unexpected_root, 1);
}

TEST_CASE("malformed XML is refused at its line under every setting", "[sdf]")
{
    sdf_setup setup;
    for(const meios::strictness strict : {meios::strictness::fail, meios::strictness::warn, meios::strictness::skip})
    {
        setup.strict = strict;
        check_refused(read_sdf("<sdf version=\"1.12\">\n<model name=\"arm\">\n<link name=\"ba", setup), diagnostic_code::xml_parse_error, 3);
        const sdf_reading forbidden = read_sdf("<sdf version=\"1.12\">\n<model name=\"arm\">\n<link name=\"b&#xFFFE;\"/></model></sdf>", setup);
        check_refused(forbidden, diagnostic_code::xml_parse_error, 3);
        CHECK(coded(forbidden, diagnostic_code::xml_parse_error, "&#xFFFE;") == 1);
        check_refused(read_sdf("", setup), diagnostic_code::xml_parse_error, 1);
        check_refused(read_sdf("<?xml version=1.12?>\n<sdf version=\"1.12\"><model name=\"arm\"><link name=\"base\"/></model></sdf>", setup), diagnostic_code::xml_parse_error, 1);
    }
}

TEST_CASE("an entity the document declares is not expanded", "[sdf]")
{
    const sdf_reading out = read_sdf("<!DOCTYPE sdf [<!ENTITY a \"arm\">]>\n<sdf version=\"1.12\"><model name=\"&a;\"><link name=\"base\"/></model></sdf>");
    CHECK(out.records.empty());
    CHECK(out.sink.calls == std::vector<std::string>{"robot &a;", "link base", "finish"});
}

TEST_CASE("a second read through one parser repeats the first", "[sdf]")
{
    for(const std::string &text : {declaring("1.12"), declaring("1.7")})
    {
        sdf_session session{sdf_setup()};
        const sdf_reading first  = session.read(text);
        const sdf_reading second = session.read(text);
        CHECK(first.sink.calls == second.sink.calls);
        CHECK(first.claims == second.claims);
        REQUIRE(first.records.size() == second.records.size());
        for(std::size_t at = 0; at < first.records.size(); ++at)
        {
            CHECK(first.records[at].message == second.records[at].message);
            CHECK(meios::to_string(first.records[at].loc) == meios::to_string(second.records[at].loc));
        }
    }
}
