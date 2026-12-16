#include "eval_policy_fixture.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <string_view>

namespace
{

constexpr meios::eval_policy lenient[] = { meios::eval_policy::skip, meios::eval_policy::warn };

constexpr std::string_view kept_property = "<xacro:property name=\"p\" value=\"${(1,2)}\"/>";
constexpr std::string_view kept_argument = "<xacro:arg name=\"a\" default=\"${(1,2)}\"/>";

std::string robot(std::string_view body)
{
    return std::string(header) + std::string(body) + "</robot>";
}

bool written(std::string_view before, std::string_view text, std::string_view expected)
{
    const std::string source = robot(std::string(before) + "<l>" + std::string(text) + "</l>");
    const std::string answer = "<l>" + std::string(expected) + "</l>";
    for(const meios::eval_policy policy : lenient)
        if(const outcome out = run(source, policy); !leaves(out, answer) || out.errors != 0)
            return false;
    return true;
}

bool left_as_written(std::string_view before, std::string_view text)
{
    return written(before, text, text);
}

bool condition_refuses(std::string_view before, std::string_view test)
{
    const std::string source = robot(std::string(before) + "<xacro:if value=\"" + std::string(test) + "\"><l/></xacro:if>");
    for(const meios::eval_policy policy : lenient)
        if(const outcome out = run(source, policy); out.expanded || out.expanded.error().code != meios::diagnostic_code::unsupported_expression)
            return false;
    return true;
}

}

TEST_CASE("kept source is written where its name stands alone", "[xacro][eval_policy]")
{
    CHECK(written(kept_property, "${p}", "${(1,2)}"));
    CHECK(written(kept_property, "x${ p }y", "x${(1,2)}y"));
    CHECK(written(kept_argument, "$(arg a)", "${(1,2)}"));
    CHECK(written(kept_argument, "$(eval a)", "${(1,2)}"));
}

TEST_CASE("an expression that computes on kept source is left as written", "[xacro][eval_policy]")
{
    for(const std::string_view text : { "${len(p)}", "${p == 'x'}", "${'1' in p}", "${[c for c in p][0]}", "${p + 'x'}", "${p.lower()}", "${p[0]}", "${[p]}", "${str(p)}", "${not p}" })
    {
        INFO(text);
        CHECK(left_as_written(kept_property, text));
    }
}

TEST_CASE("a condition that computes on kept source refuses", "[xacro][eval_policy]")
{
    CHECK(condition_refuses(kept_property, "${len(p) == 2}"));
    CHECK(condition_refuses(kept_property, "${p == 'x'}"));
    CHECK(condition_refuses(kept_property, "${not p}"));
    CHECK(condition_refuses(kept_argument, "${len('$(arg a)') == 6}"));
}

TEST_CASE("kept source stays kept through a copy, an eager property and text beside it", "[xacro][eval_policy]")
{
    const std::string property(kept_property);
    CHECK(left_as_written(property + "<xacro:property name=\"q\" value=\"${p}\"/>", "${len(q)}"));
    CHECK(left_as_written(property + "<xacro:property name=\"q\" value=\"z${p}\"/>", "${len(q)}"));
    CHECK(left_as_written("<xacro:property name=\"q\" value=\"${(1,2)}\" lazy_eval=\"false\"/>", "${len(q)}"));
    CHECK(left_as_written("<xacro:property name=\"q\" value=\"a${(1,2)}b\"/>", "${len(q)}"));
    CHECK(left_as_written("<xacro:property name=\"q\" value=\"'a${(1,2)}'\" lazy_eval=\"false\"/>", "${len(q)}"));
}

TEST_CASE("a macro parameter given an unsupported expression is kept source in the body", "[xacro][eval_policy]")
{
    const std::string call = "<xacro:m v=\"${(1,2)}\"/>";
    const std::string macro = "<xacro:macro name=\"m\" params=\"v\">";
    CHECK(condition_refuses(macro + "<xacro:if value=\"${len(v) == 2}\"><l/></xacro:if></xacro:macro>" + call, "${True}"));
    const outcome out = run(robot(macro + "<l>${v}|${len(v)}</l></xacro:macro>" + call), meios::eval_policy::skip);
    CHECK(leaves(out, "<l>${(1,2)}|${len(v)}</l>"));
}

TEST_CASE("an argument or a nested span that is kept source reaches no expression", "[xacro][eval_policy]")
{
    CHECK(left_as_written(kept_argument, "${len(xacro.arg('a'))}"));
    CHECK(left_as_written(kept_argument, "${len('$(arg a)')}"));
    CHECK(left_as_written(kept_argument, "$(eval a + 'x')"));
    CHECK(left_as_written({}, "${len('${(1,2)}')}"));
}

TEST_CASE("a name in a branch not taken and an escaped dollar are no read of kept source", "[xacro][eval_policy]")
{
    CHECK(written(kept_property, "${p if False else 1}", "1"));
    CHECK(written("<xacro:property name=\"q\" value=\"$${(1,2)}\"/>", "${len(q)}", "8"));
}

TEST_CASE("a warning names each expression left unevaluated over kept source", "[xacro][eval_policy]")
{
    const std::string body = std::string(kept_property) + "<l>${len(p)}</l>";
    CHECK(run(robot(body), meios::eval_policy::warn).warnings == 2);
    CHECK(run(robot(body), meios::eval_policy::skip).warnings == 0);
}
