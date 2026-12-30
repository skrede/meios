#include "sdf_tree.h"
#include "sdf_fixture.h"
#include "sdf_refused.h"
#include "sdf_placement.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <numbers>
#include <algorithm>

using meios::diagnostic_code;

namespace
{

constexpr double quarter = std::numbers::pi / 2.0;

const std::string shell = "<visual name=\"shell\"><pose>1 0 0 0 0 0</pose>" + whole_geometry + "</visual>";

std::string pose(const std::string &numbers, const std::string &frame = {})
{
    return "<pose degrees=\"true\"" + (frame.empty() ? "" : " relative_to=\"" + frame + '"') + '>' + numbers + "</pose>";
}

std::string link(const std::string &name, const std::string &body = {})
{
    return "<link name=\"" + name + "\">" + body + "</link>";
}

std::string joint(const std::string &name, const std::string &parent, const std::string &child, const std::string &posed = {})
{
    return "<joint name=\"" + name + "\" type=\"fixed\">" + posed + "<child>" + child + "</child><parent>" + parent + "</parent></joint>";
}

sdf_reading read_whole(const std::string &text)
{
    CAPTURE(text);
    sdf_reading out = read_sdf(in_model(text));
    REQUIRE(out.records.empty());
    return out;
}

// The one loop of a document that has no fault.
std::string closing(const std::string &text)
{
    const sdf_reading out = read_whole(text);
    REQUIRE(out.sink.loops.size() == 1);
    const meios::loop_constraint<double> &found = out.sink.loops.front();
    return found.joint + " of " + found.parent + " and " + found.child;
}

// Of the only visual in the first link, for a sink that knows of the first joint and nothing of frames.
placement first_visual(const sdf_reading &out)
{
    return composed(placed_by(out.sink.joints.at(0).origin), placed_by(out.sink.links.at(0).visuals.at(0).origin));
}

}

TEST_CASE("a robot joined to the world hangs on an added link, by a joint that holds the pose of the model", "[sdf][world]")
{
    const sdf_reading out = read_whole(pose("1 2 0 0 0 0") + link("base", pose("0 0 1 0 0 0")) + joint("anchor", " world\n", "base"));
    CHECK(out.sink.calls == std::vector<std::string>{"robot arm", "link base", "link world", "joint anchor", "finish"});
    CHECK(out.sink.floating_roots.empty());
    CHECK(out.claims == meios::all_claims);
    CHECK(out.sink.joints.at(0).parent == "world");
    CHECK(out.sink.joints.at(0).child == "base");
    check_at(out.sink.joints.at(0).origin, {1.0, 2.0, 1.0}, about_x(0.0));
    check_identity(out.sink.frames.at(1).offset);
}

TEST_CASE("a robot stands in one place, whether the model, the link or the joint is written there", "[sdf][world]")
{
    const std::string place = "1 2 1 0 0 90";
    for(const std::string &text : {pose(place) + link("base", shell) + joint("anchor", "world", "base"), link("base", pose(place) + shell) + joint("anchor", "world", "base"),
                                   link("base", pose("0 0 0 0 0 0", "anchor") + shell) + joint("anchor", "world", "base", pose(place, "__model__")),
                                   pose(place) + link("base", shell) + joint("anchor", "world", "base", pose("4 5 6 70 80 90"))})
    {
        const placement at = first_visual(read_whole(text));
        check_at({at.shift, {0.0, 0.0, 0.0}}, {1.0, 3.0, 1.0}, about_x(0.0));
        CHECK(angle_between(at.turn, about_z(quarter)) < 1e-14);
    }
}

TEST_CASE("a turned model turns the joint that holds it", "[sdf][world]")
{
    const sdf_reading out = read_whole(pose("1 2 3 90 0 0") + link("base", pose("0 0 1 0 0 0")) + joint("anchor", "world", "base", pose("0 0 0 0 0 90")));
    check_at(out.sink.joints.at(0).origin, {1.0, 1.0, 3.0}, {{{0.0, -1.0, 0.0}, {0.0, 0.0, -1.0}, {1.0, 0.0, 0.0}}});
}

TEST_CASE("the pose of the model stands in its frame record as written, and in no offset", "[sdf][world]")
{
    const sdf_reading out = read_whole(pose("1 2 3 0 0 90") + link("base", pose("0 0 1 0 0 0")) + joint("anchor", "world", "base"));
    std::vector<std::string> names;
    for(const meios::frame<double> &one : out.sink.frames)
        names.push_back(one.name + " in " + one.body);
    CHECK(names == std::vector<std::string>{"__model__ in base", "base in base", "anchor in base"});
    const meios::frame<double> &model = out.sink.frames.at(0);
    check_at(model.offset, {0.0, 0.0, -1.0}, about_x(0.0));
    REQUIRE(model.authored);
    CHECK(model.authored->degrees);
    CHECK(model.authored->translation.y == 2.0);
}

TEST_CASE("a joint of a model that stands in the place of the world has the origin that is written", "[sdf][world]")
{
    const std::string written = "<pose relative_to=\"__model__\">0.1 0.2 0.7 0.3 0.6 0.9</pose>";
    for(const std::string posed : {"", "<pose/>", "<pose>0 0 0 0 0 0</pose>", "<pose rotation_format=\"quat_xyzw\">0 0 0 0 0 0 2</pose>"})
    {
        const sdf_reading out    = read_whole(posed + link("base", pose("1 2 3 40 50 60")) + joint("anchor", "world", "base", written));
        const auto [shift, turn] = out.sink.joints.at(0).origin;
        CHECK((shift.x == 0.1 && shift.y == 0.2 && shift.z == 0.7));
        CHECK((turn.roll == 0.3 && turn.pitch == 0.6 && turn.yaw == 0.9));
        const sdf_reading at_rest = read_whole(posed + link("base") + joint("anchor", "world", "base"));
        check_identity(at_rest.sink.joints.at(0).origin);
    }
}

TEST_CASE("the link of the world is empty and stands at the first parent that names it", "[sdf][world]")
{
    const sdf_reading out =
            read_whole(joint("elbow", "base", "tip") + "\n" + joint("first", "world", "base") + "\n" + joint("second", "world", "stand") + link("tip") + link("base") + link("stand"));
    REQUIRE(out.sink.links.size() == 4);
    const meios::link<double> &world = out.sink.links.back();
    CHECK(world.name == "world");
    CHECK_FALSE((world.body || world.authored));
    CHECK((world.visuals.empty() && world.collisions.empty()));
    CHECK(spot(world.origin_loc.value()) == "2:" + std::to_string(joint("first", "", "base").find("parent>") + 1));
}

TEST_CASE("the world holds each tree by the first joint that leads to it, and a second one closes a loop", "[sdf][world]")
{
    const std::string links = link("a") + link("b") + link("c");
    const std::string first = links + joint("anchor", "world", "a");
    const std::string elbow = joint("elbow", "a", "b");
    const sdf_reading out   = read_whole(first + elbow + joint("stand", "world", "c"));
    CHECK(std::ranges::count(out.sink.links, "world", &meios::link<double>::name) == 1);
    CHECK((out.sink.floating_roots.empty() && out.sink.loops.empty()));
    CHECK(closing(first + joint("again", "world", "a")) == "again of world and a");
    CHECK(closing(first + elbow + joint("brace", "world", "b")) == "brace of world and b");
    CHECK(closing(first + joint("stand", "world", "b") + elbow) == "elbow of a and b");
    check_refused(in_model(first + "\n" + joint("elbow", "b", "a")), diagnostic_code::multiple_parents, "<joint name='elbow'> holds <link name='a'>");
}

TEST_CASE("the world stays no frame where a joint holds the model to it", "[sdf][world]")
{
    const std::string held   = joint("anchor", "world", "base");
    const std::string turned = "<joint name=\"elbow\" type=\"revolute\"><parent>base</parent><child>tip</child><axis>\n<xyz expressed_in=\"world\">0 0 1</xyz></axis></joint>";
    for(const std::string &text : {held + link("base", "\n" + pose("1 0 0 0 0 0", "world")), link("base") + "\n<frame name=\"tool\" attached_to=\"world\"/>" + held,
                                   link("base") + link("tip") + held + turned, link("base") + joint("anchor", "world", "base", "\n" + pose("1 0 0 0 0 0", "world"))})
        check_refused(in_model(text), diagnostic_code::unknown_frame, "'world' is no frame of a model");
}

TEST_CASE("a model too far from the world for a number is refused at the joint, or at the link that floats", "[sdf][world]")
{
    const std::string far = "<pose>1.5e308 0 0 0 0 0</pose>";
    check_refused(in_model(far + link("base", far) + "\n" + joint("anchor", "world", "base")), diagnostic_code::malformed_pose, "<joint name='anchor'>");
    check_refused(in_model(far + "\n" + link("base", far)), diagnostic_code::malformed_pose, "<link name='base'>");
}

TEST_CASE("a model that no joint holds to the world gets no link for it", "[sdf][world]")
{
    for(const std::string &text : {link("base"), pose("1 2 3 0 0 0") + link("base") + link("tip") + joint("elbow", "base", "tip")})
        CHECK(std::ranges::count(read_whole(text).sink.links, "world", &meios::link<double>::name) == 0);
}
