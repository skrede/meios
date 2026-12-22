#include "urdf_extension_probe.h"

#include <meios/bundle.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <sstream>
#include <string_view>

namespace
{

using anchors = std::vector<std::string>;

const std::string boxed = "<geometry><box size=\"1 1 1\"/></geometry>";

std::string with_inline(const std::string &material)
{
    return "<visual>" + boxed + "<material name=\"red\" " + material + "><color rgba=\"1 0 0 1\"/></material></visual>";
}

meios::emit_status flattened(const reading &result)
{
    meios::log_sink silent;
    std::ostringstream out;
    return meios::flatten(result.robot, out, silent).status;
}

}

TEST_CASE("a namespaced attribute arrives with its namespace, value, line and anchor", "[urdf][extension]")
{
    const reading result = read_text("<robot name=\"r\" xmlns:bb8=\"urn:bb8\">\n<link name=\"base_link\">\n<inertial>\n<mass value=\"2\"\n bb8:source=\"cad\"/>\n"
                                     "<inertia ixx=\"1\" ixy=\"0\" ixz=\"0\" iyy=\"1\" iyz=\"0\" izz=\"1\"/></inertial></link></robot>");

    CHECK(result.records.empty());
    REQUIRE(placed(result) == anchors{"source @ inertial:base_link:0:mass"});
    const meios::extension &source = result.robot.extensions.front();
    CHECK(source.kind == meios::extension_kind::attribute);
    CHECK(source.ns == "urn:bb8");
    CHECK(source.text == "cad");
    CHECK(source.loc.line == 5);
    CHECK(source.loc.file == "inline.urdf");
    CHECK(source.attributes.empty());
    CHECK(source.children.empty());
}

TEST_CASE("an attribute is anchored to the element that carries it", "[urdf][extension]")
{
    const reading result = read_text("<robot name=\"r\" xmlns:sim=\"urn:sim\" sim:a=\"1\"><link name=\"l\" sim:b=\"1\"><visual>" + boxed +
                                     "</visual><visual><geometry sim:c=\"1\"><box size=\"1 1 1\"/></geometry></visual></link><link name=\"m\"/>"
                                     "<joint name=\"j\" type=\"continuous\"><parent link=\"l\"/><child link=\"m\"/><axis xyz=\"0 0 1\" sim:d=\"1\"/></joint></robot>");

    CHECK(placed(result) == anchors{"a @ robot::0:", "b @ link:l:0:", "c @ visual:l:1:geometry", "d @ joint:j:0:axis"});
    CHECK(result.records.empty());
}

TEST_CASE("the attributes of a host keep their order and come before its elements", "[urdf][extension]")
{
    const reading result = read_text(in_robot(R"(<link name="base_link" sim:z="1" sim:a="2"><sim:x/><visual sim:m="3">)" + boxed + "</visual></link>"));

    CHECK(placed(result) == anchors{"z @ link:base_link:0:", "a @ link:base_link:0:", "x @ link:base_link:0:", "m @ visual:base_link:0:"});
}

TEST_CASE("an xml attribute on a URDF element is delivered in the XML namespace", "[urdf][extension]")
{
    const reading result = read_text(in_robot("<link name=\"base_link\" xml:lang=\"en\"/>"));

    CHECK(result.records.empty());
    REQUIRE(placed(result) == anchors{"lang @ link:base_link:0:"});
    CHECK(result.robot.extensions.front().ns == "http://www.w3.org/XML/1998/namespace");
}

TEST_CASE("an attribute of an element the reader did not read is not delivered", "[urdf][extension]")
{
    const std::string text = in_link("<visual sim:lost=\"1\"><geometry><box/></geometry></visual><visual sim:kept=\"1\">" + boxed + "</visual>");

    CHECK(placed(read_text(text, meios::strictness::warn)) == anchors{"kept @ visual:base_link:0:"});
}

TEST_CASE("an inline material written again delivers each of its attributes once", "[urdf][extension]")
{
    const reading same = read_text(in_link(with_inline("sim:a=\"1\"") + with_inline("sim:a=\"1\" sim:b=\"2\"")));

    CHECK(same.records.empty());
    CHECK(placed(same) == anchors{"a @ material:red:0:", "b @ material:red:0:"});
    CHECK(flattened(same) == meios::emit_status::ok);
}

TEST_CASE("an inline material written again with another attribute value keeps the first and names the second", "[urdf][extension]")
{
    const reading other = read_text(in_link(with_inline("sim:a=\"1\"") + with_inline("sim:a=\"2\"")));

    REQUIRE(placed(other) == anchors{"a @ material:red:0:"});
    CHECK(other.robot.extensions.front().text == "1");
    CHECK(coded(other, meios::diagnostic_code::foreign_element_dropped, "'a' in 'urn:sim'") == 1);
    CHECK(other.records.size() == 1);
    CHECK(flattened(other) == meios::emit_status::ok);
}

TEST_CASE("an attribute written twice by one name is delivered once, by its first value", "[urdf][extension]")
{
    const reading result = read_text(in_robot("<link name=\"base_link\" sim:a=\"1\" sim:a=\"2\"/>"), meios::strictness::warn);

    REQUIRE(placed(result) == anchors{"a @ link:base_link:0:"});
    CHECK(result.robot.extensions.front().text == "1");
    CHECK(coded(result, meios::diagnostic_code::duplicate_attribute) == 1);
}
