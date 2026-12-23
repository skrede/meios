#include "bundle_extension_probe.h"

#include <meios/model.h>
#include <meios/bundle.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <utility>

using meios::extension_owner;

namespace
{

const std::string xmlns_uri = "http://www.w3.org/2000/xmlns/";
const std::string xacro_uri = "http://wiki.ros.org/xacro";

meios::extension with_child(meios::extension_node child)
{
    meios::extension item = element("urn:x", "outer", at(extension_owner::robot, ""));
    item.children.push_back(std::move(child));
    return item;
}

meios::extension with_attributes(std::vector<meios::extension_attribute> attributes)
{
    meios::extension item = element("urn:x", "outer", at(extension_owner::robot, ""));
    item.attributes       = std::move(attributes);
    return item;
}

meios::extension with_text(std::string text)
{
    meios::extension item = element("urn:x", "outer", at(extension_owner::robot, ""));
    item.text             = std::move(text);
    return item;
}

meios::extension nested(std::size_t levels)
{
    meios::extension_node chain = node("urn:x", "level");
    for(std::size_t at_level = 2; at_level < levels; ++at_level)
    {
        meios::extension_node parent = node("urn:x", "level");
        parent.children.push_back(std::move(chain));
        chain = std::move(parent);
    }
    return with_child(std::move(chain));
}

std::vector<meios::extension> unwritable_cases()
{
    meios::extension_node child_xmlns = node("urn:x", "c");
    child_xmlns.attributes.push_back(attr("", "xmlns", "urn:y"));
    return {
            element("urn:x", "a b", at(extension_owner::robot, "")),
            element("urn:x", "a:b", at(extension_owner::robot, "")),
            with_child(node("urn:x", "a b")),
            with_attributes({attr("urn:x", "a:b", "1")}),
            attribute("urn:x", "a b", "1", at(extension_owner::link, "base_link")),
            element(xmlns_uri, "x", at(extension_owner::robot, "")),
            with_attributes({attr(xmlns_uri, "x", "1")}),
            element(xacro_uri, "x", at(extension_owner::robot, "")),
            with_child(node(xacro_uri, "x")),
            with_attributes({attr(xacro_uri, "x", "1")}),
            attribute("", "source", "cad", at(extension_owner::link, "base_link")),
            element("", "plugin", at(extension_owner::robot, "")),
            with_child(child_xmlns),
            with_attributes({attr("urn:a", "k", "1"), attr("urn:a", "k", "2")}),
            nested(129),
    };
}

std::vector<meios::extension> altered_content_cases()
{
    meios::extension_node padded = node("urn:x", "c");
    padded.text                  = "a ";
    meios::extension with_node   = attribute("urn:x", "k", "1", at(extension_owner::link, "base_link"));
    meios::extension with_attr   = with_node;
    with_node.children.push_back(node("urn:x", "c"));
    with_attr.attributes.push_back(attr("", "v", "1"));
    return {
            with_text(" a"),
            with_text("a\n"),
            with_text(" \t\r\n"),
            with_child(padded),
            with_node,
            with_attr,
    };
}

void require_refused(const meios::model<double> &robot)
{
    const written result = write(robot);
    REQUIRE(result.status == meios::emit_status::unwritable);
    REQUIRE(result.text.empty());
    REQUIRE(result.errors == 1);
    REQUIRE(coded(result, meios::diagnostic_code::unwritable_model) == 1);
}

void require_each_refused(const std::vector<meios::extension> &items)
{
    std::size_t index = 0;
    for(const meios::extension &item : items)
    {
        INFO("case " << index++);
        meios::model<double> robot = base_robot();
        robot.extensions.push_back(item);
        require_refused(robot);
    }
}

}

TEST_CASE("an extension the read-back would drop or reinterpret is refused and nothing is written", "[bundle][extension]")
{
    require_each_refused(unwritable_cases());
    require_each_refused(altered_content_cases());
}

TEST_CASE("two attribute extensions with one expanded name on one element are refused", "[bundle][extension]")
{
    meios::model<double> robot = base_robot();
    robot.extensions.push_back(attribute("urn:a", "k", "1", at(extension_owner::link, "base_link")));
    robot.extensions.push_back(attribute("urn:a", "k", "2", at(extension_owner::link, "base_link")));
    require_refused(robot);
}

TEST_CASE("an attribute extension keeps white space at the ends of its value", "[bundle][extension]")
{
    meios::model<double> robot = base_robot();
    robot.extensions.push_back(attribute("urn:x", "k", " a ", at(extension_owner::link, "base_link")));

    const written result = write(robot);
    REQUIRE(result.status == meios::emit_status::ok);
    REQUIRE(result.text.find("ns0:k=\" a \"") != std::string::npos);
}

TEST_CASE("a refusal is located at the extension and names it", "[bundle][extension]")
{
    meios::model<double> robot = base_robot();
    meios::extension item      = element("", "plugin", at(extension_owner::robot, ""));
    item.loc                   = meios::source_location{"robot.urdf", 7, 3};
    robot.extensions.push_back(item);

    const written result = write(robot);
    REQUIRE(result.records.size() == 1);
    REQUIRE(result.records.front().loc.line == 7);
    REQUIRE(result.records.front().message.find("<plugin>") != std::string::npos);
}

TEST_CASE("a tree of the maximum depth is written", "[bundle][extension]")
{
    meios::model<double> robot = base_robot();
    robot.extensions.push_back(nested(128));

    const written result = write(robot);
    REQUIRE(result.status == meios::emit_status::ok);
    REQUIRE(result.errors == 0);
}

TEST_CASE("the four blocks are written unprefixed", "[bundle][extension]")
{
    for(const std::string local : {"gazebo", "ros2_control", "transmission", "sensor"})
    {
        meios::model<double> robot = base_robot();
        robot.extensions.push_back(element("", local, at(extension_owner::robot, "")));

        const written result = write(robot);
        REQUIRE(result.status == meios::emit_status::ok);
        REQUIRE(result.text.find("<" + local + " />") != std::string::npos);
    }
}

TEST_CASE("a control character in extension text or a value is unencodable", "[bundle][extension]")
{
    meios::model<double> robot = base_robot();
    meios::extension item      = element("urn:x", "raw", at(extension_owner::link, "base_link"));
    item.text                  = std::string("a\x01"
                                             "b");
    robot.extensions.push_back(item);
    const written text = write(robot);
    REQUIRE(text.status == meios::emit_status::xml_unencodable);
    REQUIRE(text.errors == 1);
    REQUIRE(text.records.back().message.find("text of <ns0:raw>") != std::string::npos);

    robot.extensions.front().text.clear();
    robot.extensions.front().attributes.push_back(attr("", "v",
                                                       std::string("a\x01"
                                                                   "b")));
    const written value = write(robot);
    REQUIRE(value.status == meios::emit_status::xml_unencodable);
    REQUIRE(value.records.back().message.find("attribute 'v'") != std::string::npos);
}
