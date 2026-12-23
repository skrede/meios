#include "xacro_conflict_probe.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <string_view>

using conflict_probe::files;
using conflict_probe::binding;
using conflict_probe::uri_of_x;

namespace
{

// A second prefix the file binds against the top document's value, unrelated to the one the cases read.
std::string conflicting_q(std::string_view uri, std::string_view body)
{
    std::string text = binding(uri, body);
    text.insert(text.find(" xmlns:a"), R"( xmlns:q="urn:q2")");
    return text;
}

std::string top(std::string_view body)
{
    std::string text = binding("urn:1", body);
    text.insert(text.find(" xmlns:a"), R"( xmlns:q="urn:q1")");
    return text;
}

std::string includes(std::string_view first, std::string_view second)
{
    return top(include_tree::include(first) + include_tree::include(second));
}

std::string macro(std::string_view attributes, std::string_view body)
{
    return "<xacro:macro " + std::string(attributes) + ">" + std::string(body) + "</xacro:macro>";
}

std::string gazebo(std::string_view block)
{
    return R"(<gazebo><xacro:insert_block name=")" + std::string(block) + R"("/></gazebo>)";
}

const std::string content_inserter = macro(R"(name="m2" params="**b")", gazebo("b"));
const std::string emitter          = macro(R"(name="m")", "<gazebo><a:x/></gazebo>");
const std::string parked           = R"(<xacro:property name="b"><gazebo><a:x/></gazebo></xacro:property>)";
const std::string insert           = R"(<xacro:insert_block name="b"/>)";

}

TEST_CASE("a block passed on by a conflicting definition and inserted by its content keeps the caller's binding", "[xacro][output][namespace]")
{
    const std::string passing = macro(R"(name="m1" params="*b" xmlns:a="urn:2")", "<xacro:m2>" + insert + "</xacro:m2>");
    REQUIRE(uri_of_x(top(content_inserter + passing + "<xacro:m1><w><a:x/></w></xacro:m1>")) == "urn:1");
}

TEST_CASE("an outside macro's element passed as a block and inserted by its content keeps its own file's binding", "[xacro][output][namespace]")
{
    const files included{{"y.xacro", binding("urn:2", "<xacro:m2><xacro:m3/></xacro:m2>")}};
    const std::string wrapping = macro(R"(name="m3")", "<w><a:x/></w>");
    REQUIRE(uri_of_x(top(content_inserter + wrapping + include_tree::include("y.xacro")), included) == "urn:1");
}

TEST_CASE("an included element passed as a block and inserted by its content keeps its own file's binding", "[xacro][output][namespace]")
{
    const files included{{"y.xacro", binding("urn:2", "<xacro:m2>" + include_tree::include("z.xacro") + "</xacro:m2>")}, {"z.xacro", binding("urn:3", "<w><a:x/></w>")}};
    REQUIRE(uri_of_x(top(content_inserter + include_tree::include("y.xacro")), included) == "urn:3");
}

TEST_CASE("a block passed through three definitions by element and by content keeps the caller's binding", "[xacro][output][namespace]")
{
    const std::string third  = macro(R"(name="m3" params="**b" xmlns:a="urn:4")", gazebo("b"));
    const std::string second = macro(R"(name="m2" params="*b" xmlns:a="urn:3")", "<xacro:m3>" + insert + "</xacro:m3>");
    const std::string whole  = macro(R"(name="m1" params="*b" xmlns:a="urn:2")", "<xacro:m2>" + insert + "</xacro:m2>");
    REQUIRE(uri_of_x(top(third + second + whole + "<xacro:m1><w><a:x/></w></xacro:m1>")) == "urn:1");
    const std::string content = macro(R"(name="m1" params="**b" xmlns:a="urn:2")", "<xacro:m2>" + insert + "</xacro:m2>");
    REQUIRE(uri_of_x(top(third + second + content + "<xacro:m1><v><w><a:x/></w></v></xacro:m1>")) == "urn:1");
}

TEST_CASE("a parked element that declares the prefix itself still inserts its content under its own file's binding", "[xacro][output][namespace]")
{
    const files included{{"y.xacro", binding("urn:2", "<xacro:m2><xacro:m3/></xacro:m2>")}};
    const std::string wrapping = macro(R"(name="m3")", R"(<w xmlns:a="urn:1"><a:x/></w>)");
    REQUIRE(uri_of_x(top(content_inserter + wrapping + include_tree::include("y.xacro")), included) == "urn:1");
}

TEST_CASE("a macro called from another include keeps its binding whether or not its file conflicts elsewhere", "[xacro][output][namespace]")
{
    const std::string caller = binding("urn:2", "<xacro:m/>");
    REQUIRE(uri_of_x(includes("x.xacro", "y.xacro"), {{"x.xacro", binding("urn:1", emitter)}, {"y.xacro", caller}}) == "urn:1");
    REQUIRE(uri_of_x(includes("x.xacro", "y.xacro"), {{"x.xacro", conflicting_q("urn:1", emitter)}, {"y.xacro", caller}}) == "urn:1");
}

TEST_CASE("a block property inserted from another include keeps its binding whether or not its file conflicts elsewhere", "[xacro][output][namespace]")
{
    const std::string caller = binding("urn:2", insert);
    REQUIRE(uri_of_x(includes("x.xacro", "y.xacro"), {{"x.xacro", binding("urn:1", parked)}, {"y.xacro", caller}}) == "urn:1");
    REQUIRE(uri_of_x(includes("x.xacro", "y.xacro"), {{"x.xacro", conflicting_q("urn:1", parked)}, {"y.xacro", caller}}) == "urn:1");
}

TEST_CASE("a macro called under two nested includes keeps the binding of an enclosing or an ended file that agrees", "[xacro][output][namespace]")
{
    const std::string nested = binding("urn:2", include_tree::include("z.xacro"));
    REQUIRE(uri_of_x(includes("x.xacro", "y.xacro"), {{"x.xacro", conflicting_q("urn:1", emitter)}, {"y.xacro", nested}, {"z.xacro", binding("urn:3", "<xacro:m/>")}}) == "urn:1");

    const std::string holds = binding("urn:2", include_tree::include("x.xacro") + include_tree::include("z.xacro"));
    REQUIRE(uri_of_x(top(include_tree::include("y.xacro")), {{"x.xacro", conflicting_q("urn:2", emitter)}, {"y.xacro", holds}, {"z.xacro", binding("urn:3", "<xacro:m/>")}}) == "urn:2");
}

TEST_CASE("a macro that calls one of another include leaves each its own binding", "[xacro][output][namespace]")
{
    const std::string outer = macro(R"(name="o" xmlns:a="urn:5")", "<xacro:m/>");
    const files included{{"x.xacro", conflicting_q("urn:1", emitter)}, {"y.xacro", conflicting_q("urn:1", outer)}, {"z.xacro", binding("urn:3", "<xacro:o/>")}};
    REQUIRE(uri_of_x(top(include_tree::include("x.xacro") + include_tree::include("y.xacro") + include_tree::include("z.xacro")), included) == "urn:1");
}

TEST_CASE("a block property an outside macro stores globally keeps the binding of that macro's file", "[xacro][output][namespace]")
{
    const std::string storing = macro(R"(name="s")", R"(<xacro:property name="b" scope="global"><gazebo><a:x/></gazebo></xacro:property>)");
    REQUIRE(uri_of_x(top(storing + include_tree::include("y.xacro")), {{"y.xacro", binding("urn:2", "<xacro:s/>" + insert)}}) == "urn:1");
    const files agreeing{{"y.xacro", binding("urn:2", include_tree::include("z.xacro") + insert)}, {"z.xacro", binding("urn:1", "<xacro:s/>")}};
    REQUIRE(uri_of_x(top(storing + include_tree::include("y.xacro")), agreeing) == "urn:1");
}

TEST_CASE("a definition whose own file conflicts takes the binding of the place it is used once that include has ended", "[xacro][output][namespace]")
{
    const files called{{"x.xacro", binding("urn:2", emitter)}, {"y.xacro", binding("urn:3", "<xacro:m/>")}};
    REQUIRE(uri_of_x(includes("x.xacro", "y.xacro"), called) == "urn:3");
    const files nested{{"x.xacro", binding("urn:2", emitter)}, {"y.xacro", binding("urn:3", include_tree::include("z.xacro"))}, {"z.xacro", binding("urn:4", "<xacro:m/>")}};
    REQUIRE(uri_of_x(includes("x.xacro", "y.xacro"), nested) == "urn:4");
    const files inserted{{"x.xacro", binding("urn:2", parked)}, {"y.xacro", binding("urn:3", insert)}};
    REQUIRE(uri_of_x(includes("x.xacro", "y.xacro"), inserted) == "urn:3");
}

TEST_CASE("content inserted where only an element above binds the prefix takes the lifted or written declaration", "[xacro][output][namespace]")
{
    const std::string lifting = macro(R"(name="m1" params="*b" xmlns:a="urn:2")", insert);
    REQUIRE(uri_of_x(top(lifting + R"(<link name="l"><xacro:m1><a:x/></xacro:m1></link>)")) == "urn:2");
    const std::string calling = R"(<link name="l">)" + include_tree::include("y.xacro") + "</link>";
    REQUIRE(uri_of_x(top(macro(R"(name="m")", "<a:x/>") + calling), {{"y.xacro", binding("urn:2", "<xacro:m/>")}}) == "urn:2");
    const std::string writing = macro(R"(name="m1" params="*b")", R"(<gazebo xmlns:a="urn:2">)" + insert + "</gazebo>");
    REQUIRE(uri_of_x(top(writing + "<xacro:m1><a:x/></xacro:m1>")) == "urn:2");
}

TEST_CASE("a declaration no element takes is kept inside an element of a conflicting file", "[xacro][output][namespace]")
{
    const files conditional{{"y.xacro", binding("urn:2", R"(<gazebo><xacro:if value="1">)" + include_tree::include("z.xacro") + "</xacro:if></gazebo>")}, {"z.xacro", binding("urn:1", "<a:x/>")}};
    REQUIRE(uri_of_x(top(include_tree::include("y.xacro")), conditional) == "urn:1");
    const std::string whole    = macro(R"(name="m2" params="*b")", insert);
    const std::string declares = macro(R"(name="d" xmlns:a="urn:1")", "<w><a:x/></w>");
    REQUIRE(uri_of_x(top(whole + include_tree::include("y.xacro")), {{"y.xacro", binding("urn:2", declares + "<gazebo><xacro:m2><xacro:d/></xacro:m2></gazebo>")}}) == "urn:1");
}

TEST_CASE("a declaration of a file included among a call's arguments is dropped", "[xacro][output][namespace]")
{
    const std::string whole = macro(R"(name="m1" params="*b")", gazebo("b"));
    REQUIRE(uri_of_x(top(whole + "<xacro:m1>" + include_tree::include("i.xacro") + "</xacro:m1>"), {{"i.xacro", binding("urn:2", "<w><a:x/></w>")}}) == "urn:1");
}
