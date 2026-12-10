#include "xacro_include_tree.h"

#include <meios/xacro.h>

#include <meios/io/source_stack.h>

#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/diagnostic_code.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <filesystem>
#include <string_view>

namespace
{

using include_tree::expansion_result;

std::string include_as(std::string_view filename, std::string_view space)
{
    return "<xacro:include filename=\"" + std::string(filename) + "\" ns=\"" + std::string(space) + "\"/>";
}

std::string guarded(std::string_view condition)
{
    return "<xacro:if value=\"" + std::string(condition) + "\"><link name=\"t\"/></xacro:if><link name=\"f\"/>";
}

expansion_result expand_top(const include_tree::tree &held, std::string_view body)
{
    const std::filesystem::path document = held.write("top.xacro", include_tree::robot(body));
    meios::eval_scope scope;
    meios::log_sink silent;
    meios::source_stack sources{};
    return meios::expand(include_tree::read_file(document), scope, sources, document, meios::expansion_limits{}, silent);
}

bool takes_branch(const expansion_result &out)
{
    return include_tree::renders_link(out, "f") && include_tree::renders_link(out, "t");
}

bool skips_branch(const expansion_result &out)
{
    return include_tree::renders_link(out, "f") && !include_tree::renders_link(out, "t");
}

void write_spaces(const include_tree::tree &held)
{
    held.write("w.xacro", include_tree::robot("<xacro:property name=\"w\" value=\"7\"/>"));
    held.write("m.xacro", include_tree::robot("<xacro:macro name=\"mm\"><link name=\"mm\"/></xacro:macro>"));
}

}

TEST_CASE("a condition over a namespace is taken when the namespace binds a property", "[xacro][namespace]")
{
    const include_tree::tree held;
    write_spaces(held);
    REQUIRE(takes_branch(expand_top(held, include_as("w.xacro", "n") + guarded("${n}"))));
    REQUIRE(skips_branch(expand_top(held, include_as("m.xacro", "n") + guarded("${n}"))));
}

TEST_CASE("a conditional expression reads a bare namespace by its truth", "[xacro][namespace]")
{
    const include_tree::tree held;
    write_spaces(held);
    REQUIRE(include_tree::renders_link(expand_top(held, include_as("w.xacro", "n") + "<link name=\"${'a' if n else 'b'}\"/>"), "a"));
    REQUIRE(include_tree::renders_link(expand_top(held, include_as("m.xacro", "n") + "<link name=\"${'a' if n else 'b'}\"/>"), "b"));
}

TEST_CASE("not reads a bare namespace by its truth", "[xacro][namespace]")
{
    const include_tree::tree held;
    write_spaces(held);
    REQUIRE(include_tree::renders_link(expand_top(held, include_as("w.xacro", "n") + "<link name=\"${'y' if not n else 'z'}\"/>"), "z"));
    REQUIRE(include_tree::renders_link(expand_top(held, include_as("m.xacro", "n") + "<link name=\"l${not n}\"/>"), "lTrue"));
}

TEST_CASE("the global namespaces are true unless a property shadows the name", "[xacro][namespace]")
{
    const include_tree::tree held;
    for(const char *head : {"math", "python", "xacro"})
    {
        DYNAMIC_SECTION(head)
        {
            REQUIRE(takes_branch(expand_top(held, guarded("${" + std::string(head) + "}"))));
        }
    }
    REQUIRE(skips_branch(expand_top(held, "<xacro:property name=\"math\" value=\"0\"/>" + guarded("${math}"))));
}

TEST_CASE("a namespace read for its value still refuses", "[xacro][namespace]")
{
    const include_tree::tree held;
    write_spaces(held);
    for(const char *read : {"l${n}", "${n and 1}", "${'a' if n == 1 else 'b'}"})
    {
        DYNAMIC_SECTION(read)
        {
            const expansion_result out = expand_top(held, include_as("w.xacro", "n") + "<link name=\"" + read + "\"/>");
            REQUIRE(!out.has_value());
            CHECK(out.error().code == meios::diagnostic_code::expression_error);
            CHECK(out.error().message.find("names an include namespace") != std::string::npos);
        }
    }
}

TEST_CASE("the evaluation command binds no global namespace to take the truth of", "[xacro][namespace]")
{
    const include_tree::tree held;
    const expansion_result out = expand_top(held, "<link name=\"$(eval 'a' if xacro else 'b')\"/>");
    REQUIRE(!out.has_value());
    CHECK(out.error().message.find("binds no 'xacro' namespace") != std::string::npos);
}
