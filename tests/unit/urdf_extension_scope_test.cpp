#include "urdf_extension_probe.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <filesystem>

namespace
{

using anchors = std::vector<std::string>;
using meios::diagnostic_code;

constexpr meios::strictness every_setting[] = {meios::strictness::fail, meios::strictness::warn, meios::strictness::skip};

std::string bound(const std::string &body)
{
    return R"(<robot name="r" xmlns:a="urn:x" xmlns:b="urn:x" xmlns:c="urn:y">)" + body + "</robot>";
}

struct counting_sink
{
    std::size_t calls;

    void on_robot(const meios::robot_info &) { ++calls; }
    void on_material(const meios::material<double> &) { ++calls; }
    void on_link(const meios::link<double> &) { ++calls; }
    void on_joint(const meios::joint<double> &) { ++calls; }
    void on_extension(const meios::extension &) { ++calls; }
    void finish() { ++calls; }
};

}

TEST_CASE("a default namespace on a URDF element is ignored and disclosed once", "[urdf][extension]")
{
    for(const meios::strictness strict : every_setting)
    {
        const reading root = read_text(R"(<robot name="r" xmlns="urn:x"><link name="l"/></robot>)", strict);
        REQUIRE(root.robot.links.size() == 1);
        CHECK(root.robot.links.front().name == "l");
        CHECK(coded(root, diagnostic_code::extension_ignored, "ignoring default namespace \"urn:x\" on <robot name='r'>") == 1);
        CHECK(root.records.size() == 1);

        const reading below = read_text("<robot name=\"r\">\n<link name=\"l\" xmlns=\"urn:x\"/></robot>", strict);
        CHECK(below.robot.links.size() == 1);
        REQUIRE(below.records.size() == 1);
        CHECK(below.records.front().code == diagnostic_code::extension_ignored);
        CHECK(below.records.front().loc.line == 2);
    }
}

TEST_CASE("a declaration alone is no attribute and logs nothing", "[urdf][extension]")
{
    const reading result = read_text(R"(<robot name="r" xmlns=""><link name="l" xmlns:sim="urn:sim" xmlns:xml="http://www.w3.org/XML/1998/namespace"/></robot>)");

    CHECK(result.records.empty());
    CHECK(placed(result).empty());
}

TEST_CASE("an attribute that only starts like a declaration is an unknown one", "[urdf][extension]")
{
    const reading result = read_text(in_robot("<link name=\"l\" xmlnsx=\"1\"/>"));

    CHECK(coded(result, diagnostic_code::unknown_attribute, "'xmlnsx'") == 1);
    CHECK(result.records.size() == 1);
}

TEST_CASE("an illegal declaration on a URDF element is named once and hides the outer binding", "[urdf][extension]")
{
    const reading result =
            read_text(R"(<robot name="r" xmlns:p="urn:p"><link name="l" xmlns:p=""><visual p:a="1"><geometry><box size="1 1 1"/></geometry></visual><p:x/></link></robot>)");

    CHECK(placed(result).empty());
    CHECK(coded(result, diagnostic_code::unbound_prefix, "ignoring declaration 'xmlns:p' on <link name='l'>") == 1);
    CHECK(coded(result, diagnostic_code::unbound_prefix, "attribute 'p:a' on <visual>") == 1);
    CHECK(coded(result, diagnostic_code::unbound_prefix, "element <p:x> under <link>") == 1);
    CHECK(result.records.size() == 3);
}

TEST_CASE("each reserved prefix or namespace misused on a URDF element is named", "[urdf][extension]")
{
    for(const char *declaration :
        {R"(xmlns:xml="urn:other")", R"(xmlns:xmlns="urn:x")", R"(xmlns:q="http://www.w3.org/2000/xmlns/")", R"(xmlns:q="http://www.w3.org/XML/1998/namespace")"})
    {
        const reading result = read_text("<robot name=\"r\"><link name=\"l\"/><link name=\"m\"/><joint name=\"j\" type=\"fixed\" " + std::string(declaration) +
                                         "><parent link=\"l\"/><child link=\"m\"/></joint></robot>");
        INFO(declaration);
        CHECK(coded(result, diagnostic_code::unbound_prefix, "<joint name='j'>") == 1);
        CHECK(result.records.size() == 1);
        CHECK(result.robot.joints.size() == 1);
    }
}

TEST_CASE("a default bound to a reserved namespace is both ignored and named as illegal", "[urdf][extension]")
{
    const reading result = read_text(R"(<robot name="r" xmlns="http://www.w3.org/2000/xmlns/"><link name="l"/></robot>)");

    CHECK(coded(result, diagnostic_code::extension_ignored) == 1);
    CHECK(coded(result, diagnostic_code::unbound_prefix, "'xmlns' on <robot name='r'>") == 1);
    CHECK(result.robot.links.size() == 1);
}

TEST_CASE("an attribute that cannot be keyed by a namespace is dropped with one warning", "[urdf][extension]")
{
    const reading result = read_text(in_robot(R"(<link name="l" p:a="1" sim:b:c="1" plain="1"/>)"));

    CHECK(placed(result).empty());
    CHECK(coded(result, diagnostic_code::unbound_prefix, "'p:a' on <link>: its prefix is not bound") == 1);
    CHECK(coded(result, diagnostic_code::unbound_prefix, "'sim:b:c' on <link>: it is not a well-formed") == 1);
    CHECK(coded(result, diagnostic_code::unknown_attribute, "dropping unrecognized attribute 'plain' on <link>") == 1);
    CHECK(result.records.size() == 3);
}

TEST_CASE("an unexpanded xacro attribute is dropped and named, by prefix or by namespace", "[urdf][extension]")
{
    const reading result = read_text(in_robot(R"(<link name="l" xmlns:x="http://www.ros.org/wiki/xacro" xacro:foo="1" x:a="1"/>)"));

    CHECK(placed(result).empty());
    CHECK(coded(result, diagnostic_code::unknown_attribute, "unexpanded xacro attribute 'xacro:foo' on <link>") == 1);
    CHECK(coded(result, diagnostic_code::unknown_attribute, "unexpanded xacro attribute 'x:a' on <link>") == 1);
    CHECK(result.records.size() == 2);
}

TEST_CASE("attributes in namespaces that differ only in case are two", "[urdf][extension]")
{
    const reading result = read_text(R"(<robot name="r" xmlns:a="urn:X" xmlns:b="urn:x"><link name="l" a:k="1" b:k="2"/></robot>)");

    CHECK(result.records.empty());
    REQUIRE(result.robot.extensions.size() == 2);
    CHECK(result.robot.extensions[0].ns == "urn:X");
    CHECK(result.robot.extensions[1].ns == "urn:x");
}

TEST_CASE("two attributes with one expanded name refuse the document at every setting", "[urdf][extension]")
{
    for(const char *body : {"\n<link name=\"l\" a:k=\"1\" b:k=\"2\"/>", "<link name=\"l\"/><gazebo>\n<any a:k=\"1\" plain=\"1\" b:k=\"2\"/></gazebo>"})
        for(const meios::strictness strict : every_setting)
        {
            const reading result = read_text(bound(body), strict);
            INFO(body);
            REQUIRE(result.records.size() == 1);
            CHECK(result.records.front().loc.line == 2);
            CHECK(coded(result, diagnostic_code::duplicate_expanded_attribute, "'a:k' and 'b:k' are both 'k' in 'urn:x'") == 1);
            CHECK(result.robot.links.empty());
            CHECK(result.robot.extensions.empty());
        }
}

TEST_CASE("each element with a repeated expanded name is reported once", "[urdf][extension]")
{
    const reading result = read_text(bound(R"(<link name="l" a:k="1" b:k="2" a:m="1" b:m="2"><visual a:k="1" b:k="2"/></link>)"), meios::strictness::skip);

    CHECK(coded(result, diagnostic_code::duplicate_expanded_attribute) == 2);
}

TEST_CASE("one local name in two namespaces, or on two elements, loads", "[urdf][extension]")
{
    const reading result = read_text(bound(R"(<link name="l" a:k="1" c:k="2" k="3"/><link name="m" b:k="1"/>)"));

    CHECK(placed(result) == anchors{"k @ link:l:0:", "k @ link:l:0:", "k @ link:m:0:"});
    CHECK(coded(result, diagnostic_code::duplicate_expanded_attribute) == 0);
}

TEST_CASE("a prefix rebound below no longer collides", "[urdf][extension]")
{
    CHECK(read_text(bound(R"(<link name="l" xmlns:b="urn:z" a:k="1" b:k="2"/>)")).robot.extensions.size() == 2);
    CHECK(read_text(bound(R"(<link name="l"><c:x xmlns:b="urn:z"/></link><link name="m" a:k="1" b:k="2"/>)")).robot.links.empty());
}

TEST_CASE("a document with a repeated expanded name fails the load and hands a sink nothing", "[urdf][extension]")
{
    const std::filesystem::path document = std::filesystem::path{MEIOS_URDF_FIXTURE_DIR} / "profile" / "duplicate_expanded_attribute.urdf";
    for(const meios::strictness strict : every_setting)
    {
        meios::log_sink silent;
        meios::urdf_load_options options;
        options.strict = strict;
        CHECK_FALSE(meios::load_urdf(document, options, silent).has_value());

        counting_sink sink{0};
        const meios::load_summary summary = meios::load_urdf_into(document, options, sink, silent);
        CHECK(sink.calls == 0);
        CHECK_FALSE(meios::has(summary.claims, meios::completeness::parsed));
        REQUIRE(summary.diagnostics.size() == 1);
        CHECK(summary.diagnostics.front().code == diagnostic_code::duplicate_expanded_attribute);
    }
}
