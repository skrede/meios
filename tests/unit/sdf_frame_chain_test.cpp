#include "sdf_fixture.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <cstddef>

using meios::diagnostic_code;

namespace
{

constexpr std::size_t chain_length = 100000;

std::string pose_in(const std::string &frame)
{
    return "<pose relative_to=\"" + frame + "\">1 0 0 0 0 0</pose>";
}

std::string link(const std::string &name, const std::string &next)
{
    return "<link name=\"" + name + "\">" + pose_in(next) + "</link>";
}

std::string tool(const std::string &name, const std::string &next)
{
    return "<frame name=\"" + name + "\" attached_to=\"" + next + "\">" + pose_in(next) + "</frame>";
}

// Each element names the next one, and the last one the given name.
std::string chained(std::string (*make)(const std::string &, const std::string &), const std::string &last)
{
    std::string body;
    for(std::size_t at = 0; at < chain_length; ++at)
        body += make("n" + std::to_string(at), at + 1 == chain_length ? last : "n" + std::to_string(at + 1));
    return body;
}

void check_one_short_record(const std::string &text, const std::string &relation)
{
    const sdf_reading out = read_sdf(text);
    CHECK(out.sink.calls.empty());
    REQUIRE(out.records.size() == 1);
    CHECK(coded(out, diagnostic_code::frame_cycle, "'n99999' is " + relation + " itself, by way of 'n0', 'n1', 'n2', 'n3', 'n4', 'n5', 'n6' and 99992 more") == 1);
    CHECK(out.records.front().message.size() < 300);
}

}

TEST_CASE("a chain of many links is followed to its end", "[sdf][frame_chain]")
{
    const sdf_reading out = read_sdf(in_model(chained(link, "__model__")));
    CHECK(out.records.empty());
    REQUIRE(out.sink.links.size() == chain_length);
    CHECK(out.sink.frames.at(0).body == "n0");
    CHECK(out.sink.frames.at(0).offset.translation.x == -100000.0);
}

TEST_CASE("a chain of many frames is followed to its end", "[sdf][frame_chain]")
{
    const sdf_reading out = read_sdf(in_model(chained(tool, "base") + "<link name=\"base\"/>"));
    CHECK(out.records.empty());
    REQUIRE(out.sink.frames.size() == chain_length + 2);
    CHECK(out.sink.frames.at(2).name == "n0");
    CHECK(out.sink.frames.at(2).body == "base");
    CHECK(out.sink.frames.at(2).offset.translation.x == 100000.0);
    CHECK(out.sink.frames.back().offset.translation.x == 1.0);
}

TEST_CASE("a ring of many links gives one short record", "[sdf][frame_chain]")
{
    check_one_short_record(in_model(chained(link, "n0")), "measured in");
}

TEST_CASE("a ring of many frames gives one short record", "[sdf][frame_chain]")
{
    check_one_short_record(in_model(chained(tool, "n0") + "<link name=\"base\"/>"), "attached to");
}
