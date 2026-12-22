#include "xacro_include_tree.h"

#include <meios/xacro.h>

#include <meios/io/source_stack.h>
#include <meios/io/directory_source.h>

#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/diagnostic_code.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstdint>
#include <utility>
#include <filesystem>
#include <string_view>

namespace
{

using files = std::vector<std::pair<std::string, std::string>>;

std::string binding(std::string_view uri, std::string_view body)
{
    return R"(<robot name="probe" xmlns:a=")" + std::string(uri) + R"(" xmlns:xacro="http://www.ros.org/wiki/xacro">)" + std::string(body) + "</robot>";
}

include_tree::expansion_result expand(const std::string &top, const files &included)
{
    const include_tree::tree held;
    for(const auto &[name, text] : included)
        held.write(name, text);
    const std::filesystem::path document = held.write("top.xacro", top);
    meios::log_sink silent;
    meios::source_stack sources{meios::directory_source{held.root(), silent}};
    return include_tree::expand_file(document, sources, silent);
}

std::string shape(const std::string &top, const files &included = {})
{
    const include_tree::expansion_result out = expand(top, included);
    return out ? meios::canonical_xml(out->document) : std::string("REFUSED");
}

std::string under_outer(std::string_view body)
{
    return R"(<robot name="probe" xmlns:a="urn:1">)" + std::string(body) + "</robot>";
}

}

TEST_CASE("a macro definition's conflicting declaration is written on each element its body inserts", "[xacro][output][namespace]")
{
    const std::string defined = R"(<xacro:macro name="m" xmlns:a="urn:2"><visual><a:x/></visual><collision xmlns:a="urn:3"/></xacro:macro>)";
    REQUIRE(shape(include_tree::robot(defined + R"(<link name="l" xmlns:a="urn:1"><xacro:m/></link>)")) ==
            R"(<robot name="probe"><link name="l" xmlns:a="urn:1"><visual xmlns:a="urn:2"><a:x></a:x></visual><collision xmlns:a="urn:3"></collision></link></robot>)");
}

TEST_CASE("a conflicting declaration reaches the elements a conditional of its file inserts", "[xacro][output][namespace]")
{
    const files included{{"i.xacro", binding("urn:2", R"(<xacro:if value="1"><link name="i"/></xacro:if>)")}};
    REQUIRE(shape(binding("urn:1", include_tree::include("i.xacro")), included) == under_outer(R"(<link name="i" xmlns:a="urn:2"></link>)"));
}

TEST_CASE("a file included by one with a conflicting declaration keeps its own binding", "[xacro][output][namespace]")
{
    const std::string top = binding("urn:1", include_tree::include("r.xacro"));
    const files beside{{"r.xacro", binding("urn:2", include_tree::include("n.xacro") + R"(<link name="r"/>)")}, {"n.xacro", binding("urn:1", R"(<link name="n"/>)")}};
    REQUIRE(shape(top, beside) == under_outer(R"(<link name="n" xmlns:a="urn:1"></link><link name="r" xmlns:a="urn:2"></link>)"));
    const files within{{"r.xacro", binding("urn:2", R"(<link name="r">)" + include_tree::include("n.xacro") + "</link>")}, {"n.xacro", binding("urn:3", "<visual/>")}};
    REQUIRE(shape(top, within) == under_outer(R"(<link name="r" xmlns:a="urn:2"><visual xmlns:a="urn:3"></visual></link>)"));
}

TEST_CASE("a block a call passes keeps the binding of the call under a conflicting definition", "[xacro][output][namespace]")
{
    const std::string whole   = R"(<xacro:macro name="m" params="*b" xmlns:a="urn:2"><visual><xacro:insert_block name="b"/></visual></xacro:macro>)";
    const std::string content = R"(<xacro:macro name="m" params="**b" xmlns:a="urn:2"><visual><xacro:insert_block name="b"/></visual></xacro:macro>)";
    const std::string kept    = under_outer(R"(<visual xmlns:a="urn:2"><a:x xmlns:a="urn:1"></a:x></visual>)");
    REQUIRE(shape(binding("urn:1", whole + "<xacro:m><a:x/></xacro:m>")) == kept);
    REQUIRE(shape(binding("urn:1", content + "<xacro:m><w><a:x/></w></xacro:m>")) == kept);
}

TEST_CASE("a macro the including file defines keeps that file's binding when an included file calls it", "[xacro][output][namespace]")
{
    const std::string defined = R"(<xacro:macro name="m"><visual/></xacro:macro>)";
    const files included{{"i.xacro", binding("urn:2", R"(<link name="i"><xacro:m/></link>)")}};
    REQUIRE(shape(binding("urn:1", defined + include_tree::include("i.xacro")), included) == under_outer(R"(<link name="i" xmlns:a="urn:2"><visual xmlns:a="urn:1"></visual></link>)"));
}

TEST_CASE("the declarations written on inserted elements count against the output budget", "[xacro][output][namespace]")
{
    std::string outer;
    std::string inner;
    std::string links;
    for(int32_t i = 0; i < 400; ++i)
    {
        const std::string name = " xmlns:p" + std::to_string(i);
        outer += name + "=\"urn:1\"";
        inner += name + "=\"urn:2\"";
        links += "<link/>";
    }
    const std::string opens                  = R"(<robot xmlns:xacro="http://www.ros.org/wiki/xacro")";
    const include_tree::expansion_result out = expand(opens + outer + '>' + include_tree::include("i.xacro") + "</robot>", {{"i.xacro", opens + inner + '>' + links + "</robot>"}});
    REQUIRE_FALSE(out.has_value());
    REQUIRE(out.error().code == meios::diagnostic_code::expansion_budget_exceeded);
}

TEST_CASE("a prefix bound only above the landing element does not hold a declaration back", "[xacro][output][namespace]")
{
    const files included{{"i.xacro", binding("urn:2", "<visual/>")}};
    REQUIRE(shape(binding("urn:1", R"(<link name="l">)" + include_tree::include("i.xacro") + "<a:y/></link>"), included) ==
            under_outer(R"(<link name="l" xmlns:a="urn:2"><visual></visual><a:y></a:y></link>)"));
}

TEST_CASE("a macro an included file defines takes the binding of a later call", "[xacro][output][namespace]")
{
    const files included{{"i.xacro", binding("urn:2", R"(<xacro:macro name="m"><visual/></xacro:macro>)")}};
    REQUIRE(shape(binding("urn:1", include_tree::include("i.xacro") + "<xacro:m/>"), included) == under_outer("<visual></visual>"));
}
