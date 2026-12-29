#include "sdf_tree.h"
#include "sdf_refused.h"
#include "sdf_axis_fixture.h"
#include "sdf_mimic_fixture.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

using meios::diagnostic_code;

namespace
{

const std::string tool = "<frame name=\"tool\" attached_to=\"base\"/>";

}

TEST_CASE("a mimic that names no leader is refused at its element", "[sdf][mimic]")
{
    for(const std::string attribute : {"", " joint=\"\"", " joint=\" \t\"", " axis=\"axis\""})
        check_refused(pair_with("\n<mimic" + attribute + "/>"), diagnostic_code::dangling_mimic, "<joint name='tail'>");
}

TEST_CASE("a leader that is no joint of the model is refused at the attribute, whatever else has its name", "[sdf][mimic]")
{
    for(const std::string leader : {"none", "base", "tool", "world", "arm", "__model__", "Lead", "lead tail", "arm::lead"})
        check_refused(hand(tool + joint("lead", "") + joint("tail", "<mimic\n joint=\"" + leader + "\"/>")), diagnostic_code::dangling_mimic, "'" + leader + "'");
}

TEST_CASE("a joint that follows itself is refused at the attribute", "[sdf][mimic]")
{
    for(const std::string leader : {"tail", " tail "})
        check_refused(pair_with("<mimic\n joint=\"" + leader + "\"/>"), diagnostic_code::dangling_mimic, "itself");
}

TEST_CASE("a leader without a use for an axis is refused at the attribute, though it may have one", "[sdf][mimic]")
{
    for(const std::string type : {"fixed", "ball"})
    {
        const std::string leader = "<joint name=\"lead\" type=\"" + type + "\"><parent>base</parent><child>on_lead</child></joint>";
        const std::string tail   = joint("tail", "<mimic\n joint=\"lead\"/>");
        check_refused(hand(leader + tail), diagnostic_code::dangling_mimic, "<joint name='lead'>");
        check_refused(hand(tail + leader), diagnostic_code::dangling_mimic, "<joint name='lead'>");
        CHECK(coded(read_sdf(hand(joint("lead", "", type) + tail)), diagnostic_code::dangling_mimic, "<joint name='lead'>") == 1);
    }
}

TEST_CASE("a mimic of any axis but the first is refused at the attribute", "[sdf][mimic]")
{
    for(const std::string axis : {"axis2", " axis2 ", "Axis", "axis axis2", "lead"})
        check_refused(pair_with("<mimic joint=\"lead\"\n axis=\"" + axis + "\"/>"), diagnostic_code::unsupported_construct, "'axis'");
}

TEST_CASE("a number of a mimic that cannot be read is refused at its element, infinity too", "[sdf][mimic]")
{
    for(const std::string name : {"multiplier", "offset", "reference"})
    {
        const auto written = [&name](const std::string &text) { return pair_with(following("lead", '\n' + element(name, text))); };
        for(const std::string &text : unreadable)
            check_refused(written(text), diagnostic_code::invalid_number, name);
        for(const std::string text : {"inf", "-inf"})
            check_refused(written(text), diagnostic_code::invalid_number, name);
        check_refused(written("1 2"), diagnostic_code::vector_arity, name);
    }
}

TEST_CASE("a reference that makes the offset too large for a number is refused at the mimic", "[sdf][mimic]")
{
    for(const std::string body : {"<multiplier>1e200</multiplier><reference>1e200</reference>", "<multiplier>-1e200</multiplier><reference>1e200</reference>",
                                  "<offset>1.7e308</offset><reference>-1.7e308</reference>"})
        check_refused(pair_with('\n' + following("lead", body)), diagnostic_code::invalid_number, "<joint name='tail'>");
}

TEST_CASE("each joint that follows a wrong leader is reported, at the name", "[sdf][mimic]")
{
    const std::string text = hand(joint("lead", following("one")) + "\n" + joint("tail", following("two")) + "\n" + joint("tip", following("lead", "<offset>x</offset>")));
    const sdf_reading out  = read_sdf(text);
    CHECK(out.sink.calls.empty());
    REQUIRE(out.records.size() == 3);
    CHECK(coded(out, diagnostic_code::invalid_number) == 1);
    REQUIRE(coded(out, diagnostic_code::dangling_mimic) == 2);
    CHECK(spot(out.records[1].loc) == spot(text, "one\""));
    CHECK(spot(out.records[2].loc) == spot(text, "two\""));
}

TEST_CASE("a leader with a fault of its own is still there to follow", "[sdf][mimic]")
{
    const std::string tail = joint("tail", following("lead"));
    check_refused(hand(joint("lead", "<limit>\n<lower>x</lower></limit>") + tail), diagnostic_code::invalid_number, "lower");
    check_refused(hand("\n" + joint("lead", "", "hinge") + tail), diagnostic_code::unknown_joint_type, "'hinge'");
    check_refused(hand("\n" + joint("lead", following("none"), "hinge") + tail), diagnostic_code::unknown_joint_type, "'hinge'");
}

TEST_CASE("a mimic in an axis without a use is part of what that axis delivers", "[sdf][mimic]")
{
    for(const std::string type : {"fixed", "ball"})
        for(const std::string mimic : {"<mimic/>", "<mimic joint=\"tail\" axis=\"axis2\"><offset>x</offset></mimic>"})
        {
            const sdf_reading out = read_sdf(hand(joint("lead", "") + joint("tail", mimic, type)));
            CHECK(out.errors == 0);
            CHECK(out.records.size() == 1);
            CHECK(coded(out, diagnostic_code::unsupported_element, "<axis>") == 1);
            CHECK(placed(out) == std::vector<std::string>{"axis @ joint:tail:0:"});
            REQUIRE(out.sink.joints.size() == 2);
            CHECK_FALSE(out.sink.joints.back().couple);
        }
}
