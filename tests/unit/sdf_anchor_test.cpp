#include "sdf_fixture.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <algorithm>

namespace
{

using anchors = std::vector<std::string>;

std::string shown(const std::string &name, const std::string &body, const std::string &geometry = whole_geometry)
{
    return "<visual name=\"" + name + "\">" + geometry + body + "</visual>";
}

std::string touched(const std::string &surface)
{
    return "<collision name=\"hull\">" + whole_geometry + "<surface>" + surface + "</surface></collision>";
}

std::string meshed(const std::string &attributes, const std::string &body)
{
    return "<geometry><mesh" + attributes + "><uri>model://arm/a.stl</uri>" + body + "</mesh></geometry>";
}

// The inertial with something more on its mass, in its component ixx, and as a last child.
std::string weighed(const std::string &mass, const std::string &ixx, const std::string &body)
{
    return "<inertial><mass" + mass + ">1</mass><inertia><ixx>1" + ixx + "</ixx><ixy>0</ixy><ixz>0</ixz><iyy>1</iyy><iyz>0</iyz><izz>1</izz></inertia>" + body + "</inertial>";
}

// Foreign content is nobody's fault, so no message names it.
void check_silent_on_foreign(const sdf_reading &out)
{
    CHECK(std::ranges::none_of(out.records, [](const meios::captured_diagnostic &one) { return one.message.find("sim:") != std::string::npos; }));
}

}

TEST_CASE("content of the document and of the model belongs to the robot", "[sdf][extension]")
{
    const std::string text = "<sdf version=\"1.12\" xmlns:sim=\"urn:sim\" sim:a=\"1\"><light name=\"lamp\" type=\"spot\"/><sim:b/><model name=\"arm\" sim:c=\"1\">"
                             "<self_collide>true</self_collide><sim:d/><link name=\"base\"/></model></sdf>";
    const sdf_reading out  = read_sdf(text);
    CHECK(placed(out) == anchors{"a @ robot::0:", "light @ robot::0:", "b @ robot::0:", "c @ robot::0:", "self_collide @ robot::0:", "d @ robot::0:"});
    check_silent_on_foreign(out);
}

TEST_CASE("content of a link belongs to the link", "[sdf][extension]")
{
    const sdf_reading out =
            read_sdf(in_model("<link name=\"base\"/><link name=\"tip\" sim:a=\"1\"><gravity>false</gravity><sim:b/><sensor name=\"s\" type=\"imu\"/><pose sim:c=\"1\"/></link>"));
    CHECK(placed(out) == anchors{"a @ link:tip:0:", "gravity @ link:tip:0:", "b @ link:tip:0:", "sensor @ link:tip:0:", "c @ link:tip:0:pose"});
    check_silent_on_foreign(out);
}

TEST_CASE("content of a named frame belongs to the frame", "[sdf][extension]")
{
    const sdf_reading out = read_sdf(in_model("<link name=\"base\"/><frame name=\"tool\" sim:a=\"1\"><sim:b/><pose sim:c=\"1\"/></frame>"));
    CHECK(placed(out) == anchors{"a @ frame:tool:0:", "b @ frame:tool:0:", "c @ frame:tool:0:pose"});
    CHECK(out.records.empty());
}

TEST_CASE("content of a joint belongs to the joint", "[sdf][extension]")
{
    const std::string body = "<sim:b/><sensor name=\"s\" type=\"imu\"/><axis><xyz>1 0 0</xyz></axis><physics sim:c=\"1\"/><pose sim:d=\"1\"><sim:e/></pose>";
    for(const char *type : {"fixed", "ball"})
    {
        const sdf_reading out = read_sdf(in_joint(body, type));
        CHECK(placed(out) ==
              anchors{"b @ joint:elbow:0:", "sensor @ joint:elbow:0:", "axis @ joint:elbow:0:", "c @ joint:elbow:0:physics", "d @ joint:elbow:0:pose", "e @ joint:elbow:0:pose"});
        check_silent_on_foreign(out);
    }
}

TEST_CASE("content of an inertial belongs to the inertial under the name of its link", "[sdf][extension]")
{
    const sdf_reading out = read_sdf(in_link(weighed(" sim:a=\"1\"", "<sim:b/>", "<density>7800</density><sim:c/><pose sim:d=\"1\"/>")));
    CHECK(placed(out) == anchors{"a @ inertial:base:0:mass", "b @ inertial:base:0:inertia/ixx", "density @ inertial:base:0:", "c @ inertial:base:0:", "d @ inertial:base:0:pose"});
    check_silent_on_foreign(out);
}

TEST_CASE("content of a visual or a collision is placed by its position in the link", "[sdf][extension]")
{
    const std::string hull = touched("<sim:a/><friction><torsional><coefficient>2</coefficient></torsional></friction><contact><ode><kp>5</kp></ode></contact>");
    const sdf_reading out  = read_sdf(in_link(shown("shell", "<sim:b/>") + hull + shown("lid", "<material><ambient>1 0 0 1</ambient></material><laser_retro>2</laser_retro>")));
    CHECK(placed(out) ==
          anchors{"b @ visual:base:0:", "a @ collision:base:0:surface", "torsional @ collision:base:0:surface/friction", "contact @ collision:base:0:surface",
                  "ambient @ visual:base:1:material", "laser_retro @ visual:base:1:"});
    check_silent_on_foreign(out);
}

TEST_CASE("the position counts the shapes of one link and of one kind", "[sdf][extension]")
{
    const std::string marked = shown("a", "") + touched("<sim:x/>") + shown("b", "<sim:y/>");
    const sdf_reading out    = read_sdf(in_model("<link name=\"base\">" + marked + "</link><link name=\"tip\">" + marked + "</link>"));
    CHECK(placed(out) == anchors{"x @ collision:base:0:surface", "y @ visual:base:1:", "x @ collision:tip:0:surface", "y @ visual:tip:1:"});
}

TEST_CASE("content of a shape is anchored with the path to it", "[sdf][extension]")
{
    const std::string mesh = meshed(" optimization=\"convex_hull\" sim:a=\"1\"", "<convex_decomposition><max_convex_hulls>3</max_convex_hulls></convex_decomposition><sim:b/>");
    const sdf_reading out  = read_sdf(in_link(shown("shell", "", mesh) + shown("lid", "", "<geometry><box><size>1 1 1</size></box><sim:c/></geometry>")));
    CHECK(placed(out) ==
          anchors{"optimization @ visual:base:0:geometry/mesh", "a @ visual:base:0:geometry/mesh", "convex_decomposition @ visual:base:0:geometry/mesh",
                  "b @ visual:base:0:geometry/mesh", "c @ visual:base:1:geometry"});
    check_silent_on_foreign(out);
}
