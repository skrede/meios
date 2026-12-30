#include "sdf_tree.h"
#include "sdf_fixture.h"
#include "sdf_refused.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>

using meios::diagnostic_code;

namespace
{

constexpr std::size_t many = 100000;

const std::string base = "<link name=\"base\"/>";

std::string pose_in(const std::string &frame)
{
    return "<pose relative_to=\"" + frame + "\">1 0 0 0 0 0</pose>";
}

std::string link(const std::string &name, const std::string &body = {})
{
    return "<link name=\"" + name + "\">" + body + "</link>";
}

std::string tool(const std::string &attached, const std::string &body = {})
{
    return "<frame name=\"tool\" attached_to=\"" + attached + "\">" + body + "</frame>";
}

// The end that a cycle leads through stands last, so that it can have a line of its own.
std::string joint(const std::string &name, const std::string &parent, const std::string &child, const std::string &posed = {})
{
    return "<joint name=\"" + name + "\" type=\"fixed\">" + posed + "<parent>" + parent + "</parent>\n<child>" + child + "</child></joint>";
}

std::string on_one_line(const std::string &name, const std::string &parent, const std::string &child)
{
    return "<joint name=\"" + name + "\" type=\"fixed\"><parent>" + parent + "</parent><child>" + child + "</child></joint>";
}

// Hangs the link of the second number on the one before the first number, or on the base before the first of all.
std::string holding(std::size_t after, std::size_t held)
{
    return on_one_line("j" + std::to_string(held), after == 0 ? "base" : "n" + std::to_string(after - 1), "n" + std::to_string(held));
}

std::vector<std::int32_t> lines_of(const std::string &text, diagnostic_code code)
{
    CAPTURE(text);
    const sdf_reading out = read_sdf(text);
    CHECK(out.sink.calls.empty());
    CHECK(coded(out, code) == out.records.size());
    std::vector<std::int32_t> lines;
    for(const meios::captured_diagnostic &one : out.records)
        lines.push_back(one.loc.line);
    return lines;
}

}

TEST_CASE("a link measured in the joint that holds it is a cycle, reported where its last member stands", "[sdf][joint_graph]")
{
    const std::string arm = link("arm", pose_in("elbow"));
    check_refused(in_model(base + arm + joint("elbow", "base", "arm")), diagnostic_code::frame_cycle,
                  "<child> of <joint name='elbow'> is refused: 'elbow' is measured in itself, by way of 'arm'");
    const std::string turned = in_model(base + "<joint name=\"elbow\" type=\"fixed\"><parent>base</parent><child>arm</child></joint>\n" + arm);
    check_refused(turned, diagnostic_code::frame_cycle, "'relative_to' on <pose> is refused: 'arm' is measured in itself, by way of 'elbow'");
    CHECK(spot(read_sdf(turned).records.at(0).loc) == spot(turned, "elbow\">1"));
}

TEST_CASE("a frame that is measured in the joint it is the child of is a cycle", "[sdf][joint_graph]")
{
    const std::string both     = base + link("arm");
    const std::string measured = tool("arm", pose_in("elbow"));
    check_refused(in_model(both + measured + joint("elbow", "base", "tool")), diagnostic_code::frame_cycle, "'elbow' is measured in itself, by way of 'tool'");
    check_refused(in_model(both + on_one_line("elbow", "base", "tool") + "\n" + measured), diagnostic_code::frame_cycle, "'tool' is measured in itself, by way of 'elbow'");
}

TEST_CASE("a frame that is attached to the joint it is the child of is a cycle", "[sdf][joint_graph]")
{
    const std::string both = base + link("arm");
    const std::string held = tool("elbow", pose_in("arm"));
    check_refused(in_model(both + held + joint("elbow", "base", "tool")), diagnostic_code::frame_cycle, "<child> of <joint name='elbow'> is refused: 'elbow' is attached to itself");
    check_refused(in_model(both + on_one_line("elbow", "base", "tool") + "\n" + held), diagnostic_code::frame_cycle, "'attached_to' on <frame name='tool'> is refused: 'tool'");
}

TEST_CASE("joints that are the children of each other, or of themselves, are one cycle", "[sdf][joint_graph]")
{
    check_refused(in_model(base + joint("elbow", "base", "elbow")), diagnostic_code::frame_cycle, "<child> of <joint name='elbow'> is refused: 'elbow' is attached to itself");
    check_refused(in_model(base + joint("elbow", "base", "elbow", pose_in("base"))), diagnostic_code::frame_cycle, "'elbow' is attached to itself");
    check_refused(in_model(base + on_one_line("a", "base", "b") + joint("b", "base", "a")), diagnostic_code::frame_cycle, "'b' is attached to itself, by way of 'a'");
}

TEST_CASE("a joint measured elsewhere may hold the link that is measured in it", "[sdf][joint_graph]")
{
    const sdf_reading out = read_sdf(in_model(base + link("arm", pose_in("elbow")) + joint("elbow", "base", "arm", pose_in("base"))));
    CHECK(out.records.empty());
    REQUIRE(out.sink.joints.size() == 1);
    CHECK(out.sink.joints.front().origin.translation.x == 1.0);
    CHECK(out.sink.frames.at(2).offset.translation.x == 1.0);
}

TEST_CASE("the last joint of a loop is refused", "[sdf][joint_graph]")
{
    const std::string links = link("a") + link("b") + link("c");
    const std::string pair  = on_one_line("ab", "a", "b") + on_one_line("bc", "b", "c");
    check_refused(in_model(links + pair + "\n" + on_one_line("ca", "c", "a")), diagnostic_code::link_on_cycle, "<joint name='ca'> closes a loop");
    check_refused(in_model(links + pair + "\n" + on_one_line("ac", "a", "c")), diagnostic_code::link_on_cycle, "<joint name='ac'> closes a loop");
    check_refused(in_model(links + on_one_line("ab", "a", "b") + "\n" + on_one_line("again", "a", "b")), diagnostic_code::link_on_cycle, "<joint name='again'> closes a loop");
    check_refused(in_model(links + on_one_line("ab", "a", "b") + "\n" + on_one_line("ba", "b", "a")), diagnostic_code::link_on_cycle, "<joint name='ba'> closes a loop");
}

TEST_CASE("a refused loop withdraws the claim to a valid topology and no other", "[sdf][joint_graph]")
{
    const sdf_reading out = read_sdf(in_model(link("a") + link("b") + on_one_line("ab", "a", "b") + on_one_line("ba", "b", "a")));
    CHECK(coded(out, diagnostic_code::link_on_cycle) == 1);
    CHECK(out.claims == (meios::all_claims & ~meios::completeness::topology_valid));
}

TEST_CASE("a second parent of a link is refused at the later joint", "[sdf][joint_graph]")
{
    const std::string links = link("a") + link("b") + link("c");
    const std::string text  = in_model(links + on_one_line("ab", "a", "b") + "\n" + on_one_line("cb", "c", "b"));
    check_refused(text, diagnostic_code::multiple_parents, "<joint name='cb'> holds <link name='b'>, which <joint name='ab'> holds already");
}

TEST_CASE("a refused joint is no reason to refuse a later one", "[sdf][joint_graph]")
{
    const std::string links = link("a") + link("b") + link("c") + link("d");
    const std::string first = links + on_one_line("ab", "a", "b") + "\n" + on_one_line("cb", "c", "b");
    CHECK(lines_of(in_model(first + "\n" + on_one_line("ac", "a", "c")), diagnostic_code::multiple_parents) == std::vector<std::int32_t>{2});
    CHECK(lines_of(in_model(first + "\n" + on_one_line("db", "d", "b")), diagnostic_code::multiple_parents) == std::vector<std::int32_t>{2, 3});
}

TEST_CASE("a joint with both ends on one link is refused", "[sdf][joint_graph]")
{
    const std::string start = base + link("arm") + tool("arm") + "\n";
    for(const std::string parent : {"arm", "tool", "elbow"})
        for(const std::string child : {"arm", "tool"})
            check_refused(in_model(start + on_one_line("elbow", parent, child)), diagnostic_code::unsupported_construct, "<joint name='elbow'> has both ends on <link name='arm'>");
}

TEST_CASE("a chain of many joints is followed to its end, for each joint that hangs there", "[sdf][joint_graph]")
{
    std::string links = base;
    std::string joints;
    for(std::size_t at = 0; at < many; ++at)
    {
        links += link("n" + std::to_string(at));
        const std::size_t from = many / 2 - at - 1;
        joints += at < many / 2 ? holding(from, from) : holding(many / 2, at);
    }
    const sdf_reading out = read_sdf(in_model(links + joints));
    CHECK(out.records.empty());
    CHECK(out.sink.floating_roots.size() == 1);
    REQUIRE(out.sink.joints.size() == many);
    CHECK(out.sink.joints.front().parent == "n49998");
    CHECK(out.sink.joints.back().parent == "n49999");
}

TEST_CASE("the joint that closes a long loop is refused alone", "[sdf][joint_graph]")
{
    std::string links = base;
    std::string joints;
    for(std::size_t at = 0; at < many; ++at)
    {
        links += link("n" + std::to_string(at));
        joints += holding(at, at);
    }
    const sdf_reading out = read_sdf(in_model(links + joints + on_one_line("last", "n99999", "base")));
    CHECK(out.sink.calls.empty());
    CHECK(out.records.size() == 1);
    CHECK(coded(out, diagnostic_code::link_on_cycle, "<joint name='last'> closes a loop") == 1);
}
