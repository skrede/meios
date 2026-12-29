#include "sdf_tree.h"
#include "sdf_refused.h"
#include "sdf_axis_fixture.h"

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <string>
#include <vector>
#include <utility>

using meios::diagnostic_code;

namespace
{

const std::string quarter_about_z = "<pose degrees=\"true\">0 0 0 0 0 90</pose>";

std::string axis(const std::string &xyz, const std::string &expressed_in = {})
{
    return "<axis><xyz" + (expressed_in.empty() ? "" : " expressed_in=\"" + expressed_in + '"') + '>' + xyz + "</xyz></axis>";
}

meios::vector3<double> direction(const std::string &text)
{
    return only_joint(text).axis;
}

void check_direction(const meios::vector3<double> &found, const meios::vector3<double> &expected)
{
    CHECK(std::abs(found.x - expected.x) < 1e-15);
    CHECK(std::abs(found.y - expected.y) < 1e-15);
    CHECK(std::abs(found.z - expected.z) < 1e-15);
}

// Without any rounding.
void check_same(const meios::vector3<double> &found, const meios::vector3<double> &expected)
{
    CHECK((found.x == expected.x && found.y == expected.y && found.z == expected.z));
}

// A joint a quarter turn about z in the model, and a frame a quarter turn about x.
std::string turned(const std::string &xyz, const std::string &expressed_in)
{
    const std::string tool = "<frame name=\"tool\"><pose degrees=\"true\">4 5 6 90 0 0</pose></frame>";
    return in_model("<link name=\"base\"/><link name=\"arm\"/>" + tool + "<joint name=\"elbow\" type=\"revolute\"><parent>base</parent><child>arm</child>" + quarter_about_z +
                    axis(xyz, expressed_in) + "</joint>");
}

}

TEST_CASE("the joints that move arrive with their kind, an axis and limits", "[sdf][axis]")
{
    const std::string body = "<axis><xyz>0 1 0</xyz><limit><upper>1.5</upper></limit></axis>";

    const std::vector<std::pair<std::string, meios::joint_kind>> kinds = {
            {"revolute", meios::joint_kind::revolute}, {"continuous", meios::joint_kind::continuous}, {" prismatic ", meios::joint_kind::prismatic}};
    for(const auto &[type, kind] : kinds)
    {
        const meios::joint<double> one = only_joint(in_joint(body, type));
        CHECK(one.kind == kind);
        check_same(one.axis, {0.0, 1.0, 0.0});
        REQUIRE(one.limits);
        CHECK((one.limits->upper == 1.5 && !one.limits->upper_defaulted));
        CHECK((std::isinf(one.limits->lower) && one.limits->lower < 0.0 && one.limits->lower_defaulted));
        CHECK((std::isinf(one.limits->effort) && one.limits->effort > 0.0 && one.limits->effort_defaulted));
        CHECK((std::isinf(one.limits->velocity) && one.limits->velocity > 0.0 && one.limits->velocity_defaulted));
        CHECK_FALSE((one.couple || one.dyn || one.safety || one.calib || one.closes_loop));
    }
}

TEST_CASE("an axis is turned from the frame it names into that of its joint", "[sdf][axis]")
{
    check_direction(direction(turned("1 0 0", "__model__")), {0.0, -1.0, 0.0});
    check_direction(direction(turned("1 0 0", " base ")), {0.0, -1.0, 0.0});
    check_direction(direction(turned("0 0 1", "tool")), {-1.0, 0.0, 0.0});
    check_direction(direction(turned("1 2 2", "tool")), {-2.0 / 3.0, -1.0 / 3.0, 2.0 / 3.0});
}

TEST_CASE("an axis named in the child link does not depend on where that link stands", "[sdf][axis]")
{
    for(const std::string posed : {"", "<pose degrees=\"true\">1 2 3 90 0 0</pose>", "<pose degrees=\"true\">0 0 0 10 20 30</pose>"})
    {
        const std::string joint = "<joint name=\"elbow\" type=\"prismatic\"><parent>base</parent><child>arm</child>" + quarter_about_z + axis("1 0 0", "arm") + "</joint>";
        check_direction(direction(in_model("<link name=\"base\"/><link name=\"arm\">" + posed + "</link>" + joint)), {0.0, -1.0, 0.0});
    }
}

TEST_CASE("an axis in the frame of its joint is not turned", "[sdf][axis]")
{
    const meios::vector3<double> alone = direction(in_joint(axis("0.1 0.2 0.7"), "revolute"));
    for(const std::string frame : {"", " ", "elbow", "\telbow "})
        check_same(direction(in_joint("<pose>1 2 3 0.4 0.5 0.6</pose>" + axis("0.1 0.2 0.7", frame), "revolute")), alone);
}

TEST_CASE("an axis of any length arrives as a unit vector", "[sdf][axis]")
{
    const auto read = [](const std::string &xyz) { return direction(in_joint(axis(xyz), "revolute")); };
    check_same(read("0 0 2"), {0.0, 0.0, 1.0});
    check_same(read("0 -1e-320 0"), {0.0, -1.0, 0.0});
    check_direction(read("3e300 0 4e300"), {0.6, 0.0, 0.8});
    check_direction(read("3e-300 0 -4e-300"), {0.6, 0.0, -0.8});
    const meios::vector3<double> both = read("1 1 0");
    CHECK((both.x == both.y && both.z == 0.0));
    CHECK(std::abs(std::hypot(both.x, both.y) - 1.0) < 1e-15);
}

TEST_CASE("a joint that moves with another one is refused at the element that says so", "[sdf][axis]")
{
    for(const std::string &type : moving_types)
        check_refused(in_joint("<axis><xyz>1 0 0</xyz>\n<mimic joint=\"wrist\"/></axis>", type), diagnostic_code::unsupported_construct, "<mimic>");
}

TEST_CASE("a joint that moves is refused without an axis or a direction in it", "[sdf][axis]")
{
    for(const std::string &type : moving_types)
    {
        check_refused(in_model("<link name=\"base\"/><link name=\"arm\"/>\n<joint name=\"elbow\" type=\"" + type + "\"><parent>base</parent><child>arm</child></joint>"),
                      diagnostic_code::missing_axis, "<joint name='elbow'>");
        for(const std::string body : {"", "<xyz/>", "<xyz> </xyz>", "<xyz expressed_in=\"base\"/>", "<limit><upper>1</upper></limit>"})
            check_refused(in_joint("\n<axis>" + body + "</axis>", type), diagnostic_code::missing_axis, "<xyz>");
        for(const std::string zeros : {"0 0 0", "-0 0 -0.0", "0e5 +0 0"})
            check_refused(in_joint("<axis>\n<xyz>" + zeros + "</xyz></axis>", type), diagnostic_code::zero_axis, "<joint name='elbow'>");
    }
}

TEST_CASE("an axis that cannot be read is refused at its element", "[sdf][axis]")
{
    for(const std::string xyz : {"0 0 x", "0 0 inf", "-inf 0 0", "nan 0 0", "0 0 1e999", "0 0 1e-999", "0 0 1<sim:x/>0"})
        check_refused(in_joint("<axis>\n<xyz>" + xyz + "</xyz></axis>", "revolute"), diagnostic_code::invalid_number, "xyz");
    for(const std::string xyz : {"1", "0 1", "0 0 0 1"})
        check_refused(in_joint("<axis>\n<xyz>" + xyz + "</xyz></axis>", "revolute"), diagnostic_code::vector_arity, "xyz");
}

TEST_CASE("an axis in an unknown frame is refused at the attribute, in document order with the poses", "[sdf][axis]")
{
    for(const std::string frame : {"none", "world", "arm base", "robot::arm"})
        check_refused(in_joint("<axis>\n" + axis("0 0 1", frame).substr(6), "revolute"), diagnostic_code::unknown_frame, "'expressed_in'");
    const std::string text = in_joint("<axis>\n<xyz expressed_in=\"none\">0 0 1</xyz></axis>\n<pose relative_to=\"none\"/>", "prismatic") + "\n";
    const sdf_reading out  = read_sdf(text);
    REQUIRE(out.records.size() == 2);
    CHECK(spot(out.records.front().loc) == spot(text, "none\">0"));
    CHECK(out.records.front().message.find("<joint name='elbow'>") != std::string::npos);
    CHECK(out.records.back().loc.line == 3);
}

TEST_CASE("the frame of an axis without a use is not looked for", "[sdf][axis]")
{
    for(const std::string type : {"fixed", "ball"})
    {
        const sdf_reading out = read_sdf(in_joint(axis("0 0 0", "none"), type));
        CHECK(out.errors == 0);
        CHECK(placed(out) == std::vector<std::string>{"axis @ joint:elbow:0:"});
        REQUIRE(out.sink.joints.size() == 1);
        check_same(out.sink.joints.front().axis, {0.0, 0.0, 0.0});
    }
}
