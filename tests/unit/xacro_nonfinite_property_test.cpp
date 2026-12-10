#include <meios/xacro.h>

#include <meios/io/source_stack.h>

#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/diagnostic_code.h>

#include <catch2/catch_test_macros.hpp>

#include <string>

namespace
{

using meios::diagnostic_code;
using expansion_result = meios::expected<meios::expansion, meios::expansion_error>;

expansion_result expand_body(const std::string &body)
{
    meios::log_sink log;
    meios::source_stack sources{};
    meios::eval_scope scope;
    const std::string document = "<robot name=\"probe\" xmlns:xacro=\"http://www.ros.org/wiki/xacro\">\n" + body + "\n</robot>";
    return meios::expand(document, scope, sources, "nonfinite.xacro", meios::expansion_limits{}, log);
}

bool renders_link(const std::string &body, const std::string &name)
{
    const expansion_result out = expand_body(body);
    REQUIRE(out.has_value());
    return out->document.find("<link name=\"" + name + "\"") != std::string::npos;
}

std::string property_read(const std::string &text, const std::string &expression)
{
    return "<xacro:property name=\"p\" value=\"" + text + "\"/><link name=\"${" + expression + "}\"/>";
}

}

TEST_CASE("a property spelled as infinity in any letter case reads as infinity", "[xacro][nonfinite]")
{
    CHECK(renders_link(property_read("INFINITY", "p"), "inf"));
    CHECK(renders_link(property_read("Infinity", "p"), "inf"));
    CHECK(renders_link(property_read(" inf ", "p * 2"), "inf"));
}

TEST_CASE("a property holding a real past the double range reads as infinity", "[xacro][nonfinite]")
{
    CHECK(renders_link(property_read("1e400", "p"), "inf"));
    CHECK(renders_link(property_read("-1e400", "p"), "-inf"));
    CHECK(renders_link("<xacro:property name=\"p\" value=\"1e400\" lazy_eval=\"false\"/><link name=\"${p}\"/>", "inf"));
}

TEST_CASE("a property spelled as a negative infinity reads as one", "[xacro][nonfinite]")
{
    CHECK(renders_link(property_read("-inf", "p"), "-inf"));
    CHECK(renders_link(property_read("-INFINITY", "-p"), "inf"));
}

TEST_CASE("a property spelled as NaN in any sign or letter case reads as NaN", "[xacro][nonfinite]")
{
    CHECK(renders_link(property_read("nan", "p"), "nan"));
    CHECK(renders_link(property_read("-NaN", "p"), "nan"));
}

TEST_CASE("a property read as infinity orders past the largest finite real", "[xacro][nonfinite]")
{
    CHECK(renders_link(property_read("INFINITY", "p &gt; 1e308"), "True"));
    CHECK(renders_link(property_read("1e400", "p == 1e999"), "True"));
}

TEST_CASE("a macro parameter spelled as infinity reads as infinity", "[xacro][nonfinite]")
{
    const std::string macro = "<xacro:macro name=\"m\" params=\"x\"><link name=\"${x * 2}\"/></xacro:macro>";
    CHECK(renders_link(macro + "<xacro:m x=\"inf\"/>", "inf"));
    CHECK(renders_link(macro + "<xacro:m x=\"1e400\"/>", "inf"));
}

TEST_CASE("the evaluation command reads an argument's real past the double range as infinity", "[xacro][nonfinite]")
{
    const std::string argument = "<xacro:arg name=\"a\" default=\"1.0e400\"/>";
    CHECK(renders_link(argument + "<link name=\"$(eval a * 2)\"/>", "inf"));
    CHECK(renders_link(argument + "<link name=\"$(eval -a)\"/>", "-inf"));
    CHECK(renders_link(argument + "<link name=\"$(eval a - a)\"/>", "nan"));
}

TEST_CASE("an expression yielding the text inf stays text, so a condition over it refuses", "[xacro][nonfinite]")
{
    const expansion_result out = expand_body("<xacro:if value=\"${'inf'}\"><link name=\"t\"/></xacro:if>");
    REQUIRE_FALSE(out.has_value());
    CHECK(out.error().code == diagnostic_code::xacro_structural_error);
}
