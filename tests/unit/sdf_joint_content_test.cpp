#include "sdf_tree.h"
#include "sdf_fixture.h"
#include "sdf_placement.h"
#include "sdf_axis_fixture.h"

#include "meios/sdf/sdf_table.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <utility>
#include <algorithm>

using meios::diagnostic_code;

namespace
{

const std::vector<std::string> types = {"fixed", "ball"};

// An element that has no use in these joints: its default as the specification writes it, and another value.
struct unused
{
    std::string name;
    std::string fallback;
    std::string statement;
};

const std::string axis_defaults = "<xyz> 0 0 1.0 </xyz><limit><lower>-inf</lower><upper/><stiffness>1e8</stiffness></limit><dynamics><damping>0</damping></dynamics>";

const std::vector<unused> without_use = {
        {"gearbox_ratio", "1", "2"},          {"gearbox_reference_body", "__default__", "base"}, {"thread_pitch", "1.0", "-1.0"},
        {"screw_thread_pitch", "1.0", "0.5"}, {"axis", axis_defaults, "<xyz>1 0 0</xyz>"},       {"axis2", axis_defaults, "<limit><effort>5</effort></limit>"},
};

void check_warned(const std::string &text, const std::string &name)
{
    CAPTURE(text);
    const sdf_reading out = read_sdf(text);
    CHECK(out.errors == 0);
    CHECK(out.records.size() == 1);
    CHECK(coded(out, diagnostic_code::unsupported_element, "<" + name + "> in <joint name='elbow'>") == 1);
    CHECK(placed(out) == std::vector<std::string>{name + " @ joint:elbow:0:"});
    CHECK(out.sink.joints.size() == 1);
}

void check_silent(const std::string &text)
{
    CAPTURE(text);
    const sdf_reading out = read_sdf(text);
    CHECK(out.records.empty());
    CHECK(out.sink.extensions.empty());
    CHECK(out.sink.joints.size() == 1);
}

}

TEST_CASE("a ball joint arrives whole, and the sensor in it beside it", "[sdf][joint]")
{
    const std::string sensor = "<sensor name=\"ft\" type=\"force_torque\"><pose relative_to=\"arm\" degrees=\"true\">0 0 1 0 0 90</pose></sensor>";
    const sdf_reading out    = read_sdf(in_joint("<pose>1 2 3 0 0 0</pose>\n" + sensor, "ball"));
    CHECK(out.records.empty());
    CHECK(out.claims == meios::all_claims);
    REQUIRE(out.sink.joints.size() == 1);
    const meios::joint<double> &one = out.sink.joints.front();
    CHECK(one.kind == meios::joint_kind::ball);
    CHECK((one.parent == "base" && one.child == "arm"));
    CHECK((one.axis.x == 0.0 && one.axis.y == 0.0 && one.axis.z == 0.0));
    CHECK_FALSE((one.limits || one.couple || one.dyn || one.safety || one.calib || one.closes_loop));
    CHECK(one.origin.translation.z == 3.0);
    CHECK(one.authored);
    REQUIRE(placed(out) == std::vector<std::string>{"sensor @ joint:elbow:0:"});
    CHECK(written(out.sink.extensions.front()) == "sensor name='ft' type='force_torque' (pose relative_to='arm' degrees='true' \"0 0 1 0 0 90\")");
    CHECK(out.sink.extensions.front().loc.line == 2);
}

TEST_CASE("the frame of a joint is that of the records of its child, so a sensor in it needs no offset", "[sdf][joint]")
{
    for(const std::string &type : types)
    {
        const sdf_reading out = read_sdf(in_joint("<pose>1 2 3 0.1 0.2 0.3</pose>", type));
        const auto found      = std::ranges::find(out.sink.frames, "elbow", &meios::frame<double>::name);
        REQUIRE(found != out.sink.frames.end());
        CHECK(found->body == "arm");
        check_identity(found->offset);
    }
}

TEST_CASE("any number of sensors in a joint arrive in document order without a diagnostic", "[sdf][joint]")
{
    for(const std::string &type : types)
    {
        const sdf_reading out = read_sdf(in_joint("<sensor name=\"b\" type=\"force_torque\"/><sim:tag/><sensor name=\"a\" type=\"imu\"/>", type));
        CHECK(out.records.empty());
        std::vector<std::string> arrived;
        for(const meios::extension &item : out.sink.extensions)
            arrived.push_back(written(item));
        CHECK(arrived == std::vector<std::string>{"sensor name='b' type='force_torque'", "{urn:sim}tag", "sensor name='a' type='imu'"});
    }
}

TEST_CASE("every element the format has in a joint is read, carried, or judged for what it says", "[sdf][joint]")
{
    using namespace meios::detail;
    const sdf_child &model = *find_sdf_child(sdf_root(), "model");
    const sdf_child &joint = *find_sdf_child(sdf_element_of(model), "joint");
    std::vector<std::string> listed;
    for(const sdf_child &one : sdf_children_of(sdf_element_of(joint)))
        listed.emplace_back(one.name);
    std::vector<std::string> covered = {"parent", "child", "pose", "sensor", "physics"};
    for(const unused &one : without_use)
        covered.push_back(one.name);
    std::ranges::sort(listed);
    std::ranges::sort(covered);
    CHECK(listed == covered);
}

TEST_CASE("an element without a use in the joint is silent as long as it only writes defaults", "[sdf][joint]")
{
    for(const std::string &type : types)
        for(const unused &one : without_use)
        {
            check_silent(in_joint("<" + one.name + "/>", type));
            check_silent(in_joint(element(one.name, one.fallback), type));
            check_warned(in_joint(element(one.name, one.statement), type), one.name);
        }
}

TEST_CASE("a joint that moves about one axis has no use for the same elements but that axis", "[sdf][joint]")
{
    const std::string one_axis = "<axis><xyz>0 0 1</xyz></axis>";
    for(const std::string &type : moving_types)
        for(const unused &one : without_use)
        {
            if(one.name == "axis")
                continue;
            check_silent(in_joint(one_axis + element(one.name, one.fallback), type));
            check_warned(in_joint(one_axis + element(one.name, one.statement), type), one.name);
        }
}

TEST_CASE("the spring at the stop of a joint is silent as the default, and carried as anything else", "[sdf][joint]")
{
    for(const std::string &type : moving_types)
        for(const auto &[name, fallback] : {std::pair{"stiffness", "1e8"}, std::pair{"dissipation", "1.0"}})
        {
            check_silent(in_axis(element("limit", element(name, fallback)), type));
            const sdf_reading out = read_sdf(in_axis("<limit><lower>1</lower>" + element(name, "5") + "</limit>", type));
            CHECK((out.records.size() == 1 && coded(out, diagnostic_code::unsupported_element, "<" + std::string(name) + ">") == 1));
            CHECK(placed(out) == std::vector<std::string>{std::string(name) + " @ joint:elbow:0:axis/limit"});
        }
}

TEST_CASE("the settings for a physics engine are silent as the defaults, and each is carried by itself as anything else", "[sdf][joint]")
{
    for(const std::string type : {"fixed", "ball"})
    {
        check_silent(in_joint("<physics/>", type));
        check_silent(in_joint("<physics><simbody/><ode><cfm_damping>0</cfm_damping></ode><provide_feedback>false</provide_feedback></physics>", type));
        const sdf_reading out = read_sdf(in_joint("<physics><provide_feedback>true</provide_feedback></physics>", type));
        CHECK((out.records.size() == 1 && coded(out, diagnostic_code::unsupported_element, "<provide_feedback> in <physics>") == 1));
        CHECK(placed(out) == std::vector<std::string>{"provide_feedback @ joint:elbow:0:physics"});
    }
}

TEST_CASE("foreign content of an axis that is read keeps its place in the joint", "[sdf][joint]")
{
    const std::string body = "<axis sim:a=\"1\"><xyz sim:b=\"1\">0 0 1</xyz><limit><sim:c/><upper sim:d=\"1\">2</upper></limit><dynamics><sim:e/></dynamics></axis>";
    const sdf_reading out  = read_sdf(in_joint(body, "revolute"));
    CHECK(out.records.empty());
    CHECK(placed(out) ==
          std::vector<std::string>{"a @ joint:elbow:0:axis", "b @ joint:elbow:0:axis/xyz", "c @ joint:elbow:0:axis/limit", "d @ joint:elbow:0:axis/limit/upper",
                                   "e @ joint:elbow:0:axis/dynamics"});
}

TEST_CASE("an axis without a use arrives as the tree the document has", "[sdf][joint]")
{
    const std::string axis = "<axis sim:grade=\"a\">\n<xyz expressed_in=\"arm\">0 0 1</xyz><limit><lower>inf</lower></limit><mimic joint=\"wrist\"/><sim:tag/><axle/></axis>";
    const sdf_reading out  = read_sdf(in_joint(axis));
    CHECK(out.records.size() == 2);
    CHECK(coded(out, diagnostic_code::unsupported_element, "<axis>") == 1);
    CHECK(coded(out, diagnostic_code::unknown_element, "<axle> under <axis> is delivered as written") == 1);
    REQUIRE(placed(out) == std::vector<std::string>{"axis @ joint:elbow:0:"});
    CHECK(written(out.sink.extensions.front()) == "axis {urn:sim}grade='a' (xyz expressed_in='arm' \"0 0 1\") (limit (lower \"inf\")) (mimic joint='wrist') ({urn:sim}tag) (axle)");
}

TEST_CASE("a foreign attribute or an unknown name keeps an axis of defaults from being silent", "[sdf][joint]")
{
    for(const std::string &type : types)
    {
        check_warned(in_joint("<axis sim:grade=\"a\"/>", type), "axis");
        check_warned(in_joint("<axis><xyz sim:grade=\"a\">0 0 1</xyz></axis>", type), "axis");
    }
}
