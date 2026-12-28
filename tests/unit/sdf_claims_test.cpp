#include "sdf_mesh_fixture.h"

#include <meios/io/directory_source.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>

using meios::completeness;
using meios::diagnostic_code;

namespace
{

// Every element and attribute that is read, some defaults written out, two sensors and foreign content.
const std::string whole_model = R"(<sdf version="1.12" xmlns:sim="urn:sim" sim:by="me">
  <model name="arm" placement_frame="">
    <static>false</static>
    <self_collide>false</self_collide>
    <pose relative_to="" rotation_format="euler_rpy" degrees="false">0 0 0 0 0 0</pose>
    <link name="base">
      <gravity>true</gravity>
      <kinematic>false</kinematic>
      <pose rotation_format="quat_xyzw">0 0 0 0 0 0 1</pose>
      <inertial auto="false">
        <pose/>
        <mass>2</mass>
        <inertia><ixx>1</ixx><ixy>0</ixy><ixz>0</ixz><iyy>1</iyy><iyz>0</iyz><izz>1</izz></inertia>
      </inertial>
      <visual name="shell">
        <pose degrees="true">0 0 0 0 0 0</pose>
        <cast_shadows>true</cast_shadows>
        <geometry><mesh><uri>model://robot/meshes/arm.stl</uri><scale>1 2 3</scale></mesh></geometry>
        <material><ambient>0 0 0 1</ambient><diffuse>0.1 0.2 0.3 0.4</diffuse></material>
      </visual>
      <visual name="lid"><geometry><sphere><radius>1</radius></sphere></geometry></visual>
      <collision name="hull">
        <pose/>
        <laser_retro>0</laser_retro>
        <geometry><box><size>1 2 3</size></box></geometry>
        <surface>
          <bounce><restitution_coefficient>0</restitution_coefficient></bounce>
          <friction>
            <ode><mu>0.9</mu><mu2>0.8</mu2><fdir1>1 0 0</fdir1><slip1>0.1</slip1><slip2>0.2</slip2></ode>
            <bullet><friction>0.4</friction><friction2>0.3</friction2><fdir1>0 1 0</fdir1><rolling_friction>0.05</rolling_friction></bullet>
            <torsional><coefficient>1</coefficient></torsional>
          </friction>
          <contact/>
        </surface>
      </collision>
      <collision name="knob"><geometry><cylinder><radius>1</radius><length>2</length></cylinder></geometry></collision>
      <sensor name="imu0" type="imu"><imu/></sensor>
      <sensor name="cam0" type="camera"/>
      <sim:note>kept</sim:note>
    </link>
  </model>
</sdf>)";

sdf_reading read_whole(const std::string &gravity)
{
    const include_tree::tree held;
    held.write("robot/meshes/arm.stl", solid);
    meios::log_sink silent;
    meios::source_stack sources{meios::directory_source{held.root(), silent}};
    sdf_setup setup;
    setup.sources             = sources;
    const std::string written = "<gravity>true</gravity>";
    std::string text          = whole_model;
    const std::size_t place   = text.find(written);
    REQUIRE(place != std::string::npos);
    return read_sdf(text.replace(place, written.size(), "<gravity>" + gravity + "</gravity>"), setup);
}

}

TEST_CASE("a model of everything that is read gives no diagnostic and keeps every claim", "[sdf][claims]")
{
    const sdf_reading out = read_whole("true");
    for(const meios::captured_diagnostic &one : out.records)
        UNSCOPED_INFO(one.loc.line << ": " << one.message);
    CHECK(out.records.empty());
    CHECK(out.claims == meios::all_claims);
    CHECK(out.sink.calls == std::vector<std::string>{"robot arm", "link base", "extension by", "extension sensor", "extension sensor", "extension note", "finish"});
    REQUIRE(out.sink.links.size() == 1);
    const meios::link<double> &base = out.sink.links.front();
    CHECK(base.body);
    REQUIRE((base.visuals.size() == 2 && base.collisions.size() == 2));
    CHECK((base.visuals[0].material_inline && !base.visuals[1].material_inline));
    CHECK((base.collisions[0].surf && !base.collisions[1].surf));
}

TEST_CASE("one element that is not read withdraws the claim to a whole reading and no other", "[sdf][claims]")
{
    const sdf_reading out = read_whole("false");
    CHECK(out.records.size() == 1);
    CHECK(coded(out, diagnostic_code::unsupported_element, "<gravity>") == 1);
    CHECK(out.claims == (meios::all_claims & ~completeness::parsed));
    CHECK(out.sink.links.size() == 1);
    CHECK(out.sink.extensions.size() == 5);
}
