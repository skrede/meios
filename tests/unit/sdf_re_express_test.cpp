#include "sdf_tree.h"
#include "sdf_fixture.h"
#include "sdf_placement.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <numbers>
#include <algorithm>

namespace
{

constexpr double quarter = std::numbers::pi / 2.0;

std::string link(const std::string &name, const std::string &body = {})
{
    return "<link name=\"" + name + "\">" + body + "</link>";
}

std::string pose(const std::string &numbers, const std::string &frame = {})
{
    return "<pose degrees=\"true\"" + (frame.empty() ? "" : " relative_to=\"" + frame + '"') + '>' + numbers + "</pose>";
}

std::string joined(const std::string &name, const std::string &parent, const std::string &child, const std::string &posed = {})
{
    return "<joint name=\"" + name + "\" type=\"fixed\"><parent>" + parent + "</parent><child>" + child + "</child>" + posed + "</joint>";
}

std::string shell(const std::string &posed)
{
    return "<visual name=\"shell\">" + posed + whole_geometry + "</visual>";
}

std::string hull(const std::string &posed)
{
    return "<collision name=\"hull\">" + posed + whole_geometry + "</collision>";
}

std::string weighing(const std::string &posed)
{
    return "<inertial>" + posed + whole_inertial.substr(std::string("<inertial>").size());
}

sdf_reading read_parts(const std::vector<std::string> &parts, const std::string &canonical = "base")
{
    std::string body;
    for(const std::string &one : parts)
        body += '\n' + one;
    CAPTURE(body);
    sdf_reading out = read_sdf(in_sdf("<model name=\"robot\" canonical_link=\"" + canonical + "\">" + body + "</model>"));
    REQUIRE(out.errors == 0);
    REQUIRE(out.sink.frames.size() == parts.size() + 1);
    return out;
}

// The second time each joint stands before the links it joins.
std::vector<sdf_reading> read_both_ways(std::vector<std::string> parts, const std::string &canonical = "base")
{
    std::vector<sdf_reading> all{read_parts(parts, canonical)};
    std::ranges::reverse(parts);
    all.push_back(read_parts(parts, canonical));
    return all;
}

template<typename Record>
Record named(const std::vector<Record> &all, const std::string &name)
{
    const auto found = std::ranges::find(all, name, &Record::name);
    REQUIRE(found != all.end());
    return *found;
}

// Without any rounding.
bool same(const meios::transform<double> &a, const meios::transform<double> &b)
{
    return a.translation.x == b.translation.x && a.translation.y == b.translation.y && a.translation.z == b.translation.z && a.rotation.roll == b.rotation.roll &&
            a.rotation.pitch == b.rotation.pitch && a.rotation.yaw == b.rotation.yaw;
}

// The origin of a visual in a link that no joint holds, which is the pose as written.
meios::transform<double> alone(const std::string &posed)
{
    return read_parts({link("base", shell(posed))}).sink.links.front().visuals.at(0).origin;
}

meios::vector3<double> moved(const meios::transform<double> &by, const meios::vector3<double> &v)
{
    const matrix turn = turned_by(by.rotation);
    const auto along  = [&](std::size_t row) { return turn[row][0] * v.x + turn[row][1] * v.y + turn[row][2] * v.z; };
    return {by.translation.x + along(0), by.translation.y + along(1), by.translation.z + along(2)};
}

}

TEST_CASE("a joint whose child is a frame places the child link in its own frame", "[sdf][re_express]")
{
    const std::string base = link("base", pose("0 0 1 0 0 0"));
    const std::string arm  = link("arm", pose("0 0 10 0 0 0") + shell(""));
    const std::string grip = "<frame name=\"grip\" attached_to=\"arm\">" + pose("1 0 0 0 0 0") + "</frame>";
    for(const sdf_reading &out : read_both_ways({base, arm, grip, joined("elbow", "base", "grip", pose("0 1 0 0 0 0"))}))
    {
        REQUIRE(out.sink.joints.size() == 1);
        const meios::joint<double> &elbow = out.sink.joints.front();
        CHECK(elbow.child == "arm");
        check_at(elbow.origin, {1.0, 1.0, 9.0}, about_x(0.0));
        CHECK(elbow.authored.value().translation.y == 1.0);
        check_at(named(out.sink.links, "arm").visuals.at(0).origin, {-1.0, -1.0, 0.0}, about_x(0.0));
        check_at(named(out.sink.frames, "arm").offset, {-1.0, -1.0, 0.0}, about_x(0.0));
        check_at(named(out.sink.frames, "grip").offset, {0.0, -1.0, 0.0}, about_x(0.0));
        check_identity(named(out.sink.frames, "elbow").offset);
        check_identity(named(out.sink.frames, "base").offset);
    }
}

TEST_CASE("a joint away from its child link moves everything the link holds", "[sdf][re_express]")
{
    const std::string arm = link("arm", shell("") + hull("") + weighing(""));
    for(const sdf_reading &out : read_both_ways({link("base"), arm, joined("elbow", "base", "arm", pose("0 0 0.5 0 0 0"))}))
    {
        const meios::link<double> held = named(out.sink.links, "arm");
        check_at(held.visuals.at(0).origin, {0.0, 0.0, -0.5}, about_x(0.0));
        check_at(held.collisions.at(0).origin, {0.0, 0.0, -0.5}, about_x(0.0));
        check_at(held.body.value().origin, {0.0, 0.0, -0.5}, about_x(0.0));
        CHECK_FALSE(held.body->authored);
    }
}

TEST_CASE("a joint in the place of its child link leaves every origin as it is written", "[sdf][re_express]")
{
    const std::string numbers = "0.1 0.2 0.7 10 20 40";
    const std::string body    = pose("3 0.3 7 50 60 70") + shell(pose(numbers)) + hull(pose(numbers)) + weighing(pose(numbers));
    const auto as_written     = alone(pose(numbers));
    for(const std::string posed : {"", "<pose/>", "<pose relative_to=\"arm\">0 0 0 0 0 0</pose>", "<pose rotation_format=\"quat_xyzw\">0 0 0 0 0 0 2</pose>"})
        for(const sdf_reading &out : read_both_ways({link("base", pose("1 2 3 4 5 6")), link("arm", body), joined("elbow", "base", "arm", posed)}))
        {
            const meios::link<double> held = named(out.sink.links, "arm");
            CHECK(same(held.visuals.at(0).origin, as_written));
            CHECK(same(held.collisions.at(0).origin, as_written));
            CHECK(same(held.body.value().origin, as_written));
            CHECK(held.visuals.at(0).origin.translation.x == 0.1);
            check_identity(named(out.sink.frames, "arm").offset);
        }
}

TEST_CASE("a joint measured in its parent link has the origin that is written", "[sdf][re_express]")
{
    const std::string turned = pose("0.1 0.2 0.7 10 20 40", "base");
    for(const sdf_reading &out : read_both_ways({link("base", pose("1 2 3 4 5 6")), link("arm", pose("3 2 1 0 0 0")), joined("elbow", "base", "arm", turned)}))
        CHECK(same(out.sink.joints.at(0).origin, alone(pose("0.1 0.2 0.7 10 20 40"))));
}

TEST_CASE("the turns of the joints along a chain add up", "[sdf][re_express]")
{
    const std::string arm      = link("arm", pose("0 0 1 0 0 0") + shell(pose("0 0 0 0 0 0", "base")));
    const std::string tip      = link("tip", pose("0 0 3 0 0 0") + shell(""));
    const std::string shoulder = joined("shoulder", "base", "arm", pose("1 0 0 0 0 90"));
    const std::string elbow    = joined("elbow", "arm", "tip", pose("0 1 0 90 0 0"));
    const std::string tool     = "<frame name=\"tool\" attached_to=\"tip\">" + pose("0 0 3 0 0 0", "base") + "</frame>";
    for(const sdf_reading &out : read_both_ways({link("base"), arm, tip, shoulder, elbow, tool}, "tip"))
    {
        check_at(named(out.sink.joints, "shoulder").origin, {1.0, 0.0, 1.0}, about_z(quarter));
        check_at(named(out.sink.joints, "elbow").origin, {1.0, 1.0, 2.0}, product(about_z(-quarter), about_x(quarter)));
        check_at(named(out.sink.links, "arm").visuals.at(0).origin, {0.0, 1.0, -1.0}, about_z(-quarter));
        check_at(named(out.sink.links, "tip").visuals.at(0).origin, {0.0, 0.0, 1.0}, about_x(-quarter));
        check_at(named(out.sink.frames, "tool").offset, {0.0, 0.0, 1.0}, about_x(-quarter));
        check_at(named(out.sink.frames, "__model__").offset, {0.0, -3.0, 1.0}, about_x(-quarter));
    }
}

TEST_CASE("a pose that arrives as text is placed through the frame record of the link", "[sdf][re_express]")
{
    const std::string placed  = "<pose>1 0 0 0 0 0</pose>";
    const std::string capsule = "<visual name=\"cap\">" + placed + "<geometry><capsule><radius>1</radius><length>1</length></capsule></geometry></visual>";
    const std::string sensor  = "<sensor name=\"imu0\" type=\"imu\">" + placed + "</sensor>";
    const sdf_reading out     = read_parts({link("base"), link("arm", shell(placed) + capsule + sensor), joined("elbow", "base", "arm", pose("0 0 0.5 0 0 90"))});
    REQUIRE(out.sink.extensions.size() == 2);
    for(const meios::extension &one : out.sink.extensions)
        CHECK(written(one).find("(pose \"1 0 0 0 0 0\")") != std::string::npos);
    const meios::transform<double> offset = named(out.sink.frames, "arm").offset;
    check_at(named(out.sink.links, "arm").visuals.at(0).origin, moved(offset, {1.0, 0.0, 0.0}), turned_by(offset.rotation));
    check_at(offset, {0.0, 0.0, -0.5}, about_z(-quarter));
}

TEST_CASE("a joint, or what its child link holds, too far away for a number is refused at its pose", "[sdf][re_express]")
{
    const auto at          = [](const std::string &x, const std::string &frame) { return "<pose relative_to=\"" + frame + "\">" + x + " 0 0 0 0 0</pose>"; };
    const std::string base = link("base", at("-1e308", ""));
    const sdf_reading far  = read_sdf(in_model(base + link("arm", at("1.5e308", "")) + '\n' + joined("elbow", "base", "arm", "\n<pose/>")));
    REQUIRE(far.records.size() == 1);
    CHECK(coded(far, meios::diagnostic_code::malformed_pose, "<joint name='elbow'>") == 1);
    CHECK(far.records.front().loc.line == 3);
    const sdf_reading held = read_sdf(in_model(base + "<link name=\"arm\">" + at("1.5e308", "") + '\n' + weighing("") + "</link>" + joined("elbow", "base", "arm", at("0", "base"))));
    CHECK(held.sink.calls.empty());
    CHECK(coded(held, meios::diagnostic_code::malformed_pose, "<link name='arm'>") == 1);
    CHECK(coded(held, meios::diagnostic_code::malformed_pose, "<inertial>") == 1);
    CHECK(held.records.size() == 2);
}
