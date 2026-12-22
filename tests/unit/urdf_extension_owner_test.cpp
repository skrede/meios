#include "urdf_extension_probe.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>

namespace
{

using anchors = std::vector<std::string>;

const std::string boxed = "<geometry><box size=\"1 1 1\"/></geometry>";

std::string jointed(const std::string &body)
{
    return in_robot("<link name=\"base_link\"/><link name=\"tool\"/>" + body);
}

std::string revolute(const std::string &body)
{
    return "<joint name=\"j1\" type=\"revolute\"><parent link=\"base_link\"/><child link=\"tool\"/>" + body + "</joint>";
}

}

TEST_CASE("content of a joint is anchored to the joint with the path of its host", "[urdf][extension]")
{
    const reading result = read_text(jointed(revolute(R"(<limit effort="1" velocity="1"><sim:x/></limit><sensor name="s"/>)")));

    CHECK(placed(result) == anchors{"x @ joint:j1:0:limit", "sensor @ joint:j1:0:"});
    CHECK(result.records.empty());
}

TEST_CASE("content of a link is anchored to the link", "[urdf][extension]")
{
    CHECK(placed(read_text(in_link("<sim:x/><gazebo/>"))) == anchors{"x @ link:base_link:0:", "gazebo @ link:base_link:0:"});
}

TEST_CASE("content of a visual or collision is anchored by its index among the link's", "[urdf][extension]")
{
    const reading result = read_text(
            in_link("<visual>" + boxed + R"(</visual><visual><geometry><mesh filename="m.stl"><sim:x/></mesh></geometry></visual>)" + "<collision>" + boxed + "<sim:y/></collision>"));

    CHECK(placed(result) == anchors{"x @ visual:base_link:1:geometry/mesh", "y @ collision:base_link:0:"});
}

TEST_CASE("content of an inertial is anchored to the inertial under its link's name", "[urdf][extension]")
{
    const reading result = read_text(in_link(R"(<inertial><mass value="1"><sim:x/></mass><inertia ixx="1" ixy="0" ixz="0" iyy="1" iyz="0" izz="1"/></inertial>)"));

    CHECK(placed(result) == anchors{"x @ inertial:base_link:0:mass"});
}

TEST_CASE("content of a robot-level material is anchored to the material", "[urdf][extension]")
{
    const reading result = read_text(in_robot(R"(<material name="steel"><color rgba="1 1 1 1"><sim:y/></color><sim:x/></material><link name="base_link"/>)"));

    CHECK(placed(result) == anchors{"y @ material:steel:0:color", "x @ material:steel:0:"});
}

TEST_CASE("a dropped visual neither counts toward the index nor delivers its content", "[urdf][extension]")
{
    const std::string text = in_link("<visual><geometry><box/></geometry><sim:lost/></visual><visual>" + boxed + "<sim:kept/></visual>");

    CHECK(placed(read_text(text, meios::strictness::warn)) == anchors{"kept @ visual:base_link:0:"});
}

TEST_CASE("a dropped inertial delivers none of its content", "[urdf][extension]")
{
    const reading result = read_text(in_link("<inertial><mass value=\"1\"/><sim:lost/></inertial>"), meios::strictness::warn);

    CHECK(placed(result).empty());
    CHECK(coded(result, meios::diagnostic_code::missing_required_field) == 1);
}

TEST_CASE("a refused joint delivers none of its content", "[urdf][extension]")
{
    const reading result = read_text(jointed(revolute("<sim:lost/>")), meios::strictness::warn);

    CHECK(placed(result).empty());
    CHECK(coded(result, meios::diagnostic_code::missing_limit) == 1);
}

TEST_CASE("content of an inline material goes where the material goes", "[urdf][extension]")
{
    const std::string color = "<color rgba=\"1 0 0 1\"/><sim:x/></material></visual>";

    CHECK(placed(read_text(in_link("<visual>" + boxed + "<material name=\"red\">" + color))) == anchors{"x @ material:red:0:"});
    CHECK(placed(read_text(in_link("<visual>" + boxed + "<material name=\"\">" + color), meios::strictness::warn)) == anchors{"x @ visual:base_link:0:material"});
}

TEST_CASE("content of a material a visual only references stays with the visual", "[urdf][extension]")
{
    const reading result = read_text(in_robot(R"(<material name="red"><color rgba="1 0 0 1"/></material><link name="base_link"><visual>)" + boxed +
                                              R"(<material name="red"><sim:x/></material></visual></link>)"));

    CHECK(placed(result) == anchors{"x @ visual:base_link:0:material"});
}

TEST_CASE("a refused inline material delivers none of its content", "[urdf][extension]")
{
    const std::string text = in_link("<visual>" + boxed + R"(<material name="red"><color rgba="1 0"/><sim:lost/></material></visual>)");

    CHECK(placed(read_text(text, meios::strictness::warn)).empty());
}

TEST_CASE("content of a repeated element the reader ignores is ignored with it", "[urdf][extension]")
{
    const std::string shapes = R"(<visual><geometry><cylinder radius="1" length="1"><sim:unread/></cylinder><box size="1 1 1"><sim:read/></box></geometry></visual>)";
    const std::string axes   = R"(<limit effort="1" velocity="1"/><axis xyz="0 0 1"><sim:read/></axis><axis xyz="1 0 0"><sim:unread/></axis>)";

    CHECK(placed(read_text(in_link(shapes))) == anchors{"read @ visual:base_link:0:geometry/box"});
    CHECK(placed(read_text(jointed(revolute(axes)))) == anchors{"read @ joint:j1:0:axis"});
}

TEST_CASE("extensions of several owners arrive in document order", "[urdf][extension]")
{
    const reading result = read_text(in_robot("<gazebo/><joint name=\"j1\" type=\"fixed\"><parent link=\"base_link\"/><child link=\"tool\"/><sim:a/></joint>"
                                              "<link name=\"base_link\"><visual>" +
                                              boxed + "<sim:b/></visual><sim:c/></link><link name=\"tool\"/><material name=\"steel\"><color rgba=\"1 1 1 1\"/><sim:d/></material>"));

    CHECK(placed(result) == anchors{"gazebo @ robot::0:", "a @ joint:j1:0:", "b @ visual:base_link:0:", "c @ link:base_link:0:", "d @ material:steel:0:"});
}

TEST_CASE("unexpanded xacro is dropped and named, by prefix or by namespace", "[urdf][extension]")
{
    const reading result = read_text(in_link(R"(<xacro:property name="a" value="1"/><x:if xmlns:x="http://ros.org/wiki/xacro"/>)"));

    CHECK(placed(result).empty());
    CHECK(coded(result, meios::diagnostic_code::unknown_element, "unexpanded xacro element <xacro:property name='a'> under <link>") == 1);
    CHECK(coded(result, meios::diagnostic_code::unknown_element, "unexpanded xacro element <x:if> under <link>") == 1);
    CHECK(result.records.size() == 2);
}

TEST_CASE("an element whose name resolves to no namespace is dropped with one warning", "[urdf][extension]")
{
    const reading result = read_text(in_link(R"(<p:x/><a:b:c/><sim:y xmlns:sim=""/>)"));

    CHECK(placed(result).empty());
    CHECK(coded(result, meios::diagnostic_code::unbound_prefix, "<p:x>") == 1);
    CHECK(coded(result, meios::diagnostic_code::unbound_prefix, "<a:b:c>") == 1);
    CHECK(coded(result, meios::diagnostic_code::unbound_prefix, "<sim:y>") == 1);
    CHECK(result.records.size() == 3);
}

TEST_CASE("a declaration reaches its element's content and no sibling of it", "[urdf][extension]")
{
    const reading result = read_text("<robot name=\"r\" xmlns:p=\"urn:outer\"><link name=\"base_link\" xmlns:p=\"urn:inner\"><p:x/><visual>" + boxed +
                                     "<p:x/></visual></link><link name=\"tool\"><p:x/></link><p:x/></robot>");

    std::vector<std::string> uris;
    for(const meios::extension &item : result.robot.extensions)
        uris.push_back(item.ns);
    CHECK(uris == std::vector<std::string>{"urn:inner", "urn:inner", "urn:outer", "urn:outer"});
}

TEST_CASE("no namespace matter refuses a load at any document-validity setting", "[urdf][extension]")
{
    for(const meios::strictness strict : {meios::strictness::fail, meios::strictness::warn, meios::strictness::skip})
    {
        const reading result = read_text(in_link("<p:x/><a:b:c/><xacro:if/><sim:x/>"), strict);
        CHECK(placed(result) == anchors{"x @ link:base_link:0:"});
        CHECK(result.records.size() == 3);
    }
}

TEST_CASE("a block name is matched exactly", "[urdf][extension]")
{
    const reading result = read_text(in_robot("<link name=\"base_link\"/><Gazebo/>"));

    CHECK(placed(result).empty());
    CHECK(coded(result, meios::diagnostic_code::unknown_element, "dropping unrecognized element <Gazebo> under <robot>") == 1);
}

TEST_CASE("a foreign tree past the depth bound is named once and the rest still arrives", "[urdf][extension]")
{
    constexpr std::size_t levels = 200;
    std::string deep;
    for(std::size_t level = 0; level < levels; ++level)
        deep += "<sim:d>";
    for(std::size_t level = 0; level < levels; ++level)
        deep += "</sim:d>";
    const reading result = read_text(in_link(deep + "<sim:kept/>"));

    CHECK(placed(result) == anchors{"kept @ link:base_link:0:"});
    CHECK(coded(result, meios::diagnostic_code::foreign_element_dropped) == 1);
    CHECK(result.records.size() == 1);
}
