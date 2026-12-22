#include "bundle_extension_probe.h"

#include <meios/model.h>
#include <meios/bundle.h>

#include <meios/sink/sink_capabilities.h>

#include <catch2/catch_test_macros.hpp>

#include <string>

using meios::extension_owner;

static_assert(meios::takes_extensions<meios::urdf_writer>);

TEST_CASE("a foreign element anchored to a link is written under that link", "[bundle][extension]")
{
    meios::model<double> robot = base_robot();
    meios::extension item      = element("urn:sim", "plugin", at(extension_owner::link, "base_link"));
    item.attributes.push_back(attr("", "name", "p"));
    item.text = "on";
    robot.extensions.push_back(item);

    const written result = write(robot);
    REQUIRE(result.status == meios::emit_status::ok);
    REQUIRE(result.text ==
            "<?xml version=\"1.0\"?>\n<robot name=\"r\" xmlns:ns0=\"urn:sim\">\n  <link name=\"base_link\">\n"
            "    <ns0:plugin name=\"p\">on</ns0:plugin>\n  </link>\n</robot>\n");
}

TEST_CASE("each owner and path names the element that holds the extension", "[bundle][extension]")
{
    meios::model<double> robot = full_robot();
    robot.extensions.push_back(element("urn:x", "top", at(extension_owner::robot, "")));
    robot.extensions.push_back(element("urn:x", "shine", at(extension_owner::material, "steel")));
    robot.extensions.push_back(element("urn:x", "soft", at(extension_owner::joint, "j1", 0, "limit")));
    robot.extensions.push_back(element("urn:x", "skin", at(extension_owner::visual, "base_link", 1, "geometry/mesh")));
    robot.extensions.push_back(element("urn:x", "hull", at(extension_owner::collision, "base_link")));
    robot.extensions.push_back(element("urn:x", "cad", at(extension_owner::inertial, "base_link", 0, "mass")));

    const written result = write(robot);
    REQUIRE(result.status == meios::emit_status::ok);
    REQUIRE(result.errors == 0);
    REQUIRE(result.text.find("<ns0:shine />\n  </material>") != std::string::npos);
    REQUIRE(result.text.find("<ns0:soft />\n    </limit>") != std::string::npos);
    REQUIRE(result.text.find("<ns0:skin />\n        </mesh>") != std::string::npos);
    REQUIRE(result.text.find("<ns0:hull />\n    </collision>") != std::string::npos);
    REQUIRE(result.text.find("<ns0:cad />\n      </mass>") != std::string::npos);
    REQUIRE(result.text.find("</joint>\n  <ns0:top />\n</robot>") != std::string::npos);
}

TEST_CASE("an attribute extension is written onto the element its path names", "[bundle][extension]")
{
    meios::model<double> robot = full_robot();
    robot.extensions.push_back(attribute("urn:bb8", "source", "cad", at(extension_owner::inertial, "base_link", 0, "mass")));

    const written result = write(robot);
    REQUIRE(result.status == meios::emit_status::ok);
    REQUIRE(result.text.find("xmlns:ns0=\"urn:bb8\"") != std::string::npos);
    REQUIRE(result.text.find("<mass value=\"0.0\" ns0:source=\"cad\" />") != std::string::npos);
}

TEST_CASE("prefixes number distinct URIs in order of first appearance after the robot's attributes", "[bundle][extension]")
{
    meios::model<double> robot = base_robot();
    robot.version              = "1.0";
    robot.extensions.push_back(element("urn:b", "one", at(extension_owner::robot, "")));
    robot.extensions.push_back(element("urn:a", "two", at(extension_owner::robot, "")));
    robot.extensions.push_back(element("urn:b", "three", at(extension_owner::robot, "")));

    const written result = write(robot);
    REQUIRE(result.text.find("<robot name=\"r\" version=\"1.0\" xmlns:ns0=\"urn:b\" xmlns:ns1=\"urn:a\">") != std::string::npos);
    REQUIRE(before(result.text, "<ns0:one />", "<ns1:two />"));
    REQUIRE(before(result.text, "<ns1:two />", "<ns0:three />"));
}

TEST_CASE("prefixes follow a tree in pre-order: element, its attributes, then its children", "[bundle][extension]")
{
    meios::model<double> robot = base_robot();
    meios::extension item      = element("urn:p", "root", at(extension_owner::robot, ""));
    item.attributes.push_back(attr("urn:q", "k", "v"));
    item.children.push_back(node("urn:r", "first"));
    item.children.front().children.push_back(node("urn:s", "deep"));
    item.children.push_back(node("urn:t", "second"));
    robot.extensions.push_back(item);

    const written result = write(robot);
    REQUIRE(result.text.find("xmlns:ns0=\"urn:p\" xmlns:ns1=\"urn:q\" xmlns:ns2=\"urn:r\" xmlns:ns3=\"urn:s\" "
                             "xmlns:ns4=\"urn:t\"") != std::string::npos);
    REQUIRE(result.text.find("<ns0:root ns1:k=\"v\">\n    <ns2:first>\n      <ns3:deep />\n    </ns2:first>\n"
                             "    <ns4:second />\n  </ns0:root>") != std::string::npos);
}

TEST_CASE("URIs differing only in case get two prefixes", "[bundle][extension]")
{
    meios::model<double> robot = base_robot();
    robot.extensions.push_back(element("urn:A", "x", at(extension_owner::robot, "")));
    robot.extensions.push_back(element("urn:a", "x", at(extension_owner::robot, "")));

    const written result = write(robot);
    REQUIRE(result.text.find("xmlns:ns0=\"urn:A\" xmlns:ns1=\"urn:a\"") != std::string::npos);
}

TEST_CASE("the XML namespace is written with xml and never declared", "[bundle][extension]")
{
    meios::model<double> robot = base_robot();
    meios::extension item      = element("urn:x", "note", at(extension_owner::link, "base_link"));
    item.attributes.push_back(attr("http://www.w3.org/XML/1998/namespace", "lang", "en"));
    robot.extensions.push_back(item);

    const written result = write(robot);
    REQUIRE(result.text.find("<ns0:note xml:lang=\"en\" />") != std::string::npos);
    REQUIRE(result.text.find("xmlns:xml") == std::string::npos);
    REQUIRE(result.text.find("xmlns:ns1") == std::string::npos);
}

TEST_CASE("an empty-URI child and an empty-URI block are written unprefixed, with no default declared", "[bundle][extension]")
{
    meios::model<double> robot = base_robot();
    meios::extension foreign   = element("urn:x", "outer", at(extension_owner::robot, ""));
    foreign.children.push_back(node("", "plain"));
    robot.extensions.push_back(foreign);
    meios::extension block = element("", "gazebo", at(extension_owner::link, "base_link"));
    block.children.push_back(node("", "material"));
    block.children.front().text = "Gazebo/Grey";
    robot.extensions.push_back(block);

    const written result = write(robot);
    REQUIRE(result.status == meios::emit_status::ok);
    REQUIRE(result.text.find("<ns0:outer>\n    <plain />\n  </ns0:outer>") != std::string::npos);
    REQUIRE(result.text.find("<gazebo>\n      <material>Gazebo/Grey</material>\n    </gazebo>") != std::string::npos);
    REQUIRE(result.text.find("xmlns=") == std::string::npos);
}

TEST_CASE("several extensions on one host keep their arrival order", "[bundle][extension]")
{
    meios::model<double> robot = base_robot();
    robot.extensions.push_back(element("urn:x", "c", at(extension_owner::link, "base_link")));
    robot.extensions.push_back(element("urn:x", "a", at(extension_owner::link, "base_link")));
    robot.extensions.push_back(element("urn:x", "b", at(extension_owner::link, "base_link")));

    const written result = write(robot);
    REQUIRE(result.text.find("<ns0:c />\n    <ns0:a />\n    <ns0:b />") != std::string::npos);
}

TEST_CASE("an extension at the axis of a fixed joint writes the axis from the record", "[bundle][extension]")
{
    meios::model<double> robot = full_robot();
    robot.joints.front().kind  = meios::joint_kind::fixed;
    robot.joints.front().axis  = meios::vector3<double>{1.0, 0.0, 0.0};
    const written bare         = write(robot);
    REQUIRE(bare.text.find("<axis") == std::string::npos);

    robot.extensions.push_back(element("urn:x", "mark", at(extension_owner::joint, "j1", 0, "axis")));
    const written result = write(robot);
    REQUIRE(result.status == meios::emit_status::ok);
    REQUIRE(result.text.find("<axis xyz=\"1.0 0.0 0.0\">\n      <ns0:mark />\n    </axis>") != std::string::npos);
    REQUIRE(before(result.text, "<origin", "<axis"));
}

TEST_CASE("an anchor with no element in the written file is skipped with a warning", "[bundle][extension]")
{
    meios::model<double> robot = full_robot();
    robot.joints.front().limits.reset();
    robot.extensions.push_back(element("urn:x", "lost", at(extension_owner::link, "ghost")));
    robot.extensions.push_back(element("urn:x", "soft", at(extension_owner::joint, "j1", 0, "limit")));
    robot.extensions.push_back(element("urn:x", "pin", at(extension_owner::frame, "tip")));
    robot.extensions.push_back(element("urn:y", "kept", at(extension_owner::link, "tool")));

    const written result = write(robot);
    REQUIRE(result.status == meios::emit_status::ok);
    REQUIRE(result.errors == 0);
    REQUIRE(coded(result, meios::diagnostic_code::unwritable_model) == 3);
    REQUIRE(result.records.front().message.find("link 'ghost'") != std::string::npos);
    REQUIRE(result.text.find("<ns0:kept />") != std::string::npos);
    REQUIRE(result.text.find("urn:x") == std::string::npos);
}

TEST_CASE("text and values are written as delivered, and a bare extension as an empty element", "[bundle][extension]")
{
    meios::model<double> robot = base_robot();
    meios::extension item      = element("urn:x", "raw", at(extension_owner::link, "base_link"));
    item.attributes.push_back(attr("", "v", " a<b&\"c\" "));
    item.text = "  1 < 2 & 3  ";
    robot.extensions.push_back(item);
    robot.extensions.push_back(element("urn:x", "flag", at(extension_owner::link, "base_link")));

    const written result = write(robot);
    REQUIRE(result.text.find("<ns0:raw v=\" a&lt;b&amp;&quot;c&quot; \">  1 &lt; 2 &amp; 3  </ns0:raw>") != std::string::npos);
    REQUIRE(result.text.find("<ns0:flag />") != std::string::npos);
}
