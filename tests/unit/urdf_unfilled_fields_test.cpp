#include "field_probe.h"

#include <meios/io.h>
#include <meios/urdf.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <sstream>
#include <filesystem>

using probe::errors;
using probe::carries;
using probe::outcome;
using probe::walk;

namespace
{

const std::string placed_link_and_joint =
    "  <link name=\"base\">\n"
    "    <visual><origin xyz=\"1 2 3\" rpy=\"0 0 1\"/><geometry><box size=\"1 1 1\"/></geometry></visual>\n"
    "  </link>\n"
    "  <link name=\"tip\"/>\n"
    "  <joint name=\"j\" type=\"revolute\">\n"
    "    <origin xyz=\"0 0 1\"/>\n"
    "    <parent link=\"base\"/>\n    <child link=\"tip\"/>\n"
    "    <axis xyz=\"0 0 1\"/>\n"
    "    <limit lower=\"-1\" upper=\"1\" effort=\"1\" velocity=\"1\"/>\n"
    "  </joint>\n";

const std::string placed_parts =
    "  <link name=\"base\">\n"
    "    <inertial><origin xyz=\"0 0 0.5\"/><mass value=\"2\"/>"
    "<inertia ixx=\"1\" ixy=\"0\" ixz=\"0\" iyy=\"1\" iyz=\"0\" izz=\"1\"/></inertial>\n"
    "    <visual><origin xyz=\"1 0 0\"/><geometry><sphere radius=\"1\"/></geometry></visual>\n"
    "    <collision><origin rpy=\"0 1 0\"/><geometry><sphere radius=\"1\"/></geometry></collision>\n"
    "  </link>\n";

const std::string ball_joint =
    "  <link name=\"base\"/>\n"
    "  <link name=\"tip\"/>\n"
    "  <joint name=\"j\" type=\"ball\">\n"
    "    <parent link=\"base\"/>\n    <child link=\"tip\"/>\n"
    "  </joint>\n";

constexpr meios::strictness every_strictness[] = { meios::strictness::fail, meios::strictness::warn,
                                                   meios::strictness::skip };

}

TEST_CASE("the reader leaves the authored pose of a link and a joint empty", "[urdf][fields]")
{
    for(const meios::strictness strict : every_strictness)
    {
        const outcome out = walk(placed_link_and_joint, strict);
        REQUIRE(errors(out) == 0);
        REQUIRE(out.robot.links.size() == 2);
        REQUIRE(out.robot.joints.size() == 1);
        REQUIRE_FALSE(out.robot.links.at(0).authored.has_value());
        REQUIRE_FALSE(out.robot.joints.at(0).authored.has_value());
        REQUIRE(out.robot.joints.at(0).origin.translation.z == 1.0);
        REQUIRE(out.robot.joints.at(0).origin.translation.x == 0.0);
    }
}

TEST_CASE("the reader leaves the authored pose of a visual, a collision and an inertial empty", "[urdf][fields]")
{
    for(const meios::strictness strict : every_strictness)
    {
        const outcome out = walk(placed_parts, strict);
        REQUIRE(errors(out) == 0);
        REQUIRE(out.robot.links.size() == 1);
        const meios::link<double> &base = out.robot.links.at(0);
        REQUIRE(base.body.has_value());
        REQUIRE(base.visuals.size() == 1);
        REQUIRE(base.collisions.size() == 1);
        REQUIRE_FALSE(base.body->authored.has_value());
        REQUIRE_FALSE(base.visuals.at(0).authored.has_value());
        REQUIRE_FALSE(base.collisions.at(0).authored.has_value());
        REQUIRE(base.visuals.at(0).origin.translation.x == 1.0);
    }
}

TEST_CASE("the reader leaves the friction surface of a collision empty", "[urdf][fields]")
{
    for(const meios::strictness strict : every_strictness)
    {
        const outcome out = walk(placed_parts, strict);
        REQUIRE(errors(out) == 0);
        REQUIRE(out.robot.links.at(0).collisions.size() == 1);
        REQUIRE_FALSE(out.robot.links.at(0).collisions.at(0).surf.has_value());
    }
}

TEST_CASE("the reader refuses a ball joint type, which URDF does not declare", "[urdf][fields]")
{
    const outcome out = walk(ball_joint, meios::strictness::fail);
    REQUIRE(carries(out, meios::level::error, meios::diagnostic_code::unknown_joint_type));
    for(const meios::joint<double> &edge : out.robot.joints)
        REQUIRE(edge.kind != meios::joint_kind::ball);
}

TEST_CASE("a URDF load records no frame, floating root, loop constraint or extension", "[urdf][fields]")
{
    std::ostringstream out;
    meios::log_sink_s log{ out };
    meios::world_recorder recorder(log, meios::topology_policy::fail);
    meios::load_urdf_into(std::filesystem::path{ MEIOS_URDF_FIXTURE_DIR } / "branched_all_joints.urdf",
                     meios::urdf_load_options{}, recorder);

    REQUIRE(recorder.ok());
    const meios::model<double> &robot = recorder.result();
    REQUIRE(robot.links.size() == 7);
    REQUIRE(robot.frames.empty());
    REQUIRE(robot.floating_roots.empty());
    REQUIRE(robot.loops.empty());
    REQUIRE(robot.extensions.empty());
}
