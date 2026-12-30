#include "sdf_fixture.h"
#include "sdf_joint_text.h"
#include "sdf_placement.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <utility>

using meios::loop_kind;
using meios::diagnostic_code;

namespace
{

constexpr double quarter = std::numbers::pi / 2.0;

const std::string cut_there = "closes no loop that could be cut there";

// The lines of the second parents, each of which has to have the way out for its place in the list, or none if it is empty.
std::vector<std::int32_t> refused(const std::string &words, const names &ways_out)
{
    CAPTURE(words);
    const sdf_reading out = read_sdf(joined(words));
    CHECK(out.sink.calls.empty());
    REQUIRE(out.records.size() == ways_out.size());
    CHECK(coded(out, diagnostic_code::multiple_parents) == ways_out.size());
    for(std::size_t at = 0; at < ways_out.size(); ++at)
        CHECK(out.records[at].message.ends_with(cut_there + ways_out[at]));
    return lines_of(out);
}

std::string way_out(const std::string &link, const std::string &holder, const std::string &late)
{
    const auto joint = [](const std::string &name) { return "<joint name='" + name + "'>"; };
    return "; to cut the ring of joints through <link name='" + link + "'> at " + joint(holder) + " instead, write " + joint(late) + " before " + joint(holder) + ", or mark " +
            joint(holder) + " with <must_be_loop_joint>";
}

}

TEST_CASE("a joint of each type closes a loop of its kind, and stays the joint that is written", "[sdf][loop]")
{
    const std::string pose  = "<pose>0 0 1 0 0 0</pose>";
    const std::string moved = pose + "<axis><xyz>0 0 2</xyz><limit><lower>-1</lower><upper>2</upper><effort>3</effort></limit><dynamics><damping>4</damping></dynamics></axis>";
    for(const auto &[type, kind] : std::vector<std::pair<std::string, loop_kind>>{
                {"fixed", loop_kind::fixed}, {"revolute", loop_kind::hinge}, {"continuous", loop_kind::hinge}, {"prismatic", loop_kind::slider}, {"ball", loop_kind::ball}})
    {
        CAPTURE(type);
        const bool moves      = type != "fixed" && type != "ball";
        const sdf_reading out = read_sdf(in_model(link_text("a") + link_text("b") + on_one_line("ab", "a", "b") + on_one_line("brace", "a", "b", type, moves ? moved : pose)));
        REQUIRE(cut_of(out) == cut{{"brace"}, {"a"}});
        const meios::joint<double> &closing         = out.sink.joints.back();
        const meios::loop_constraint<double> &found = out.sink.loops.front();
        CHECK((found.kind == kind && found.parent == "a" && found.child == "b"));
        CHECK((found.axis.x == 0.0 && found.axis.y == 0.0 && found.axis.z == (moves ? 1.0 : 0.0) && closing.axis.z == found.axis.z));
        CHECK((closing.limits.has_value() == moves && closing.dyn.has_value() == moves));
        CHECK((!moves || (closing.limits->lower == -1.0 && closing.limits->upper == 2.0 && closing.limits->effort == 3.0 && closing.dyn->damping == 4.0)));
        CHECK(closing.authored.value().translation.z == 1.0);
        CHECK((closing.origin.translation.z == 1.0 && found.parent_offset.translation.z == 1.0 && found.child_offset.translation.z == 1.0));
    }
}

TEST_CASE("the two offsets of a loop lead to one place from links that are turned", "[sdf][loop]")
{
    const std::string links = link_text("a", "<pose>1 0 0 0 0 0</pose>") + link_text("b", "<pose degrees=\"true\">0 2 0 0 0 90</pose>") + link_text("c", "<pose degrees=\"true\">0 0 3 90 0 0</pose>");
    const std::string tree  = on_one_line("ab", "a", "b") + on_one_line("ac", "a", "c", "fixed", "<pose>0 0 1 0 0 0</pose>");
    const sdf_reading out   = read_sdf(in_model(links + tree + on_one_line("bc", "b", "c", "fixed", "<pose degrees=\"true\">1 0 0 90 0 0</pose>")));
    REQUIRE(cut_of(out) == cut{{"bc"}, {"a"}});
    const meios::loop_constraint<double> &found = out.sink.loops.front();
    const matrix from_b                         = {{{0.0, -1.0, 0.0}, {-1.0, 0.0, 0.0}, {0.0, 0.0, -1.0}}};
    check_at(found.parent_offset, {-2.0, -1.0, 3.0}, from_b);
    check_at(out.sink.joints.back().origin, {-2.0, -1.0, 3.0}, from_b);
    check_at(found.child_offset, {1.0, 0.0, -1.0}, about_x(quarter));
    check_at(out.sink.frames.back().offset, {1.0, 0.0, -1.0}, about_x(quarter));
}

TEST_CASE("the last joint of a ring closes it, and the link it leads to floats", "[sdf][loop]")
{
    CHECK(cut_of("ab bc ca") == cut{{"ca"}, {"a"}});
    CHECK(cut_of("ab ba") == cut{{"ba"}, {"a"}});
    CHECK(cut_of("ab1 ab2") == cut{{"ab2"}, {"a"}});
}

TEST_CASE("a second joint to a link closes a loop that later joints complete", "[sdf][loop]")
{
    CHECK(cut_of("ab cb ac") == cut{{"cb"}, {"a"}});
    CHECK(cut_of("dc rc gd gr") == cut{{"rc"}, {"g"}});
    CHECK(cut_of("wg gd dc rc gr") == cut{{"rc"}, {}});
}

TEST_CASE("the world is a link of a loop, and the origin of the joint that closes it there holds the pose of the model", "[sdf][loop]")
{
    CHECK(cut_of("wa1 wa2") == cut{{"wa2"}, {}});
    const sdf_reading out = read_sdf(joined("wa ab wb", "<pose degrees=\"true\">1 2 3 0 0 90</pose>"));
    REQUIRE(cut_of(out) == cut{{"wb"}, {}});
    CHECK((out.sink.loops.front().parent == "world" && out.sink.loops.front().child == "b"));
    check_at(out.sink.loops.front().parent_offset, {1.0, 2.0, 3.0}, about_z(quarter));
    check_identity(out.sink.loops.front().child_offset);
}

TEST_CASE("loops that share a joint, or lie in each other, are each closed by a joint of their own", "[sdf][loop]")
{
    CHECK(cut_of("ab bc ac bd ad") == cut{{"ac", "ad"}, {"a"}});
    CHECK(cut_of("ab bc cd ac ad") == cut{{"ac", "ad"}, {"a"}});
}

TEST_CASE("a second parent whose two links nothing else joins is refused, and is told of no ring where there is none", "[sdf][loop]")
{
    CHECK(refused("ab cb", {""}) == std::vector<std::int32_t>{3});
    CHECK(refused("ab cb cd ad", {"", ""}) == std::vector<std::int32_t>{3, 5});
}

TEST_CASE("a joint that enters a ring late is refused with the way to cut the ring where it enters", "[sdf][loop]")
{
    CHECK(refused("ab bc ca xb", {way_out("b", "ab", "xb")}) == std::vector<std::int32_t>{5});
    CHECK(cut_of("xb ab bc ca") == cut{{"ab"}, {"x"}});
    CHECK(cut_of("ab bc ca xa") == cut{{"ca"}, {"x"}});
    CHECK(refused("ab bc ca xb yc", {way_out("b", "ab", "xb"), way_out("c", "bc", "yc")}) == std::vector<std::int32_t>{5, 6});
}

TEST_CASE("a joint with both ends on one link is refused beside a loop, which is not", "[sdf][loop]")
{
    const sdf_reading out = read_sdf(joined("ab bb ab2"));
    CHECK(out.sink.calls.empty());
    CHECK(coded(out, diagnostic_code::unsupported_construct, "<joint name='bb'> has both ends on <link name='b'>") == 1);
    CHECK(lines_of(out) == std::vector<std::int32_t>{3});
}

TEST_CASE("many joints that wait for the last one to join their links all close loops", "[sdf][loop]")
{
    std::string joints;
    for(const std::string from : {"hub", "late"})
        for(std::size_t at = 0; at < many; ++at)
            joints += on_one_line(from + std::to_string(at), from, "x" + std::to_string(at));
    const sdf_reading out = read_sdf(in_model(link_text("hub") + link_text("late") + numbered("x", many) + joints + on_one_line("last", "hub", "late")));
    const cut found       = cut_of(out);
    CHECK(found.floating == names{"hub"});
    REQUIRE(found.closing.size() == many);
    CHECK((found.closing.front() == "late0" && found.closing.back() == "late99999"));
}

TEST_CASE("a long chain that is written twice from its end is closed by each joint of the second time", "[sdf][loop]")
{
    std::string joints;
    for(const std::string time : {"first", "second"})
        for(std::size_t at = many - 1; at > 0; --at)
            joints += on_one_line(time + std::to_string(at), "x" + std::to_string(at - 1), "x" + std::to_string(at));
    const cut found = cut_of(read_sdf(in_model(numbered("x", many) + joints)));
    CHECK(found.floating == names{"x0"});
    REQUIRE(found.closing.size() == many - 1);
    CHECK((found.closing.front() == "second99999" && found.closing.back() == "second1"));
}

TEST_CASE("each of many joints that enter a long ring late is told how to cut it", "[sdf][loop]")
{
    std::string ring;
    std::string late;
    for(std::size_t at = 0; at < many; ++at)
    {
        const std::string held = "x" + std::to_string((at + 1) % many);
        ring += on_one_line("to_" + held, "x" + std::to_string(at), held);
        late += held == "x0" ? "" : on_one_line("late_" + held, "late", held);
    }
    const sdf_reading out = read_sdf(in_model(numbered("x", many) + link_text("late") + ring + late));
    CHECK(out.sink.calls.empty());
    CHECK(coded(out, diagnostic_code::multiple_parents, cut_there + "; to cut the ring of joints through <link name='x") == many - 1);
    REQUIRE(out.records.size() == many - 1);
    CHECK(out.records.back().message.ends_with(way_out("x99999", "to_x99999", "late_x99999")));
}
