#include "eval_python_fixture.h"

#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <string>
#include <utility>
#include <optional>
#include <functional>
#include <string_view>

namespace
{

bool renders_after(std::string_view declared, std::string_view expression, std::string_view expected)
{
    INFO(declared << " then " << expression);
    const auto handle = std::make_shared<meios::evaluator_handle>(meios::python_evaluator{});
    const std::string document = std::string(header) + std::string(declared) + "<l>" + std::string(expression) + "</l></robot>";
    return leaves(run(document, meios::eval_policy::fail, handle), "<l>" + std::string(expected) + "</l>");
}

}

TEST_CASE("a dict crossing a xacro:property boundary is re-hydrated for nested subscripts",
          "[eval_python]")
{
    const auto handle = std::make_shared<meios::evaluator_handle>(meios::python_evaluator{});
    const std::string document = std::string(header)
        + "<xacro:property name=\"config\" value=\"${xacro.load_yaml('limits.yaml')}\"/>"
        + "<xacro:property name=\"section\" value=\"${config['limits']}\"/>"
        + "<l>${section['shoulder']['max']}</l></robot>";
    const outcome resolved = run(document, meios::eval_policy::fail, handle,
                                 "limits:\n  shoulder:\n    max: 42\n");
    REQUIRE(resolved.expanded.has_value());
    REQUIRE(leaves(resolved, "<l>42</l>"));
}

TEST_CASE("a yaml mapping keeps dotted access after a subscript hop across a property boundary",
          "[eval_python]")
{
    const auto handle = std::make_shared<meios::evaluator_handle>(meios::python_evaluator{});
    const std::string document = std::string(header)
        + "<xacro:property name=\"config\" value=\"${xacro.load_yaml('limits.yaml')}\"/>"
        + "<xacro:property name=\"section\" value=\"${config['limits']}\"/>"
        + "<l>${section.shoulder.max}</l></robot>";
    const outcome resolved = run(document, meios::eval_policy::fail, handle,
                                 "limits:\n  shoulder:\n    max: 42\n");
    REQUIRE(resolved.expanded.has_value());
    REQUIRE(leaves(resolved, "<l>42</l>"));
}

TEST_CASE("a dotted read of a yaml joint limit resolves after two subscript hops", "[eval_python]")
{
    const auto handle = std::make_shared<meios::evaluator_handle>(meios::python_evaluator{});
    const std::string document = std::string(header)
        + "<xacro:property name=\"config\" value=\"${xacro.load_yaml('limits.yaml')}\"/>"
        + "<xacro:property name=\"lim\" value=\"${config['limits']['shoulder']}\"/>"
        + "<l>${lim.lower}</l></robot>";
    const outcome resolved = run(document, meios::eval_policy::fail, handle,
                                 "limits:\n  shoulder:\n    lower: -1.5\n");
    REQUIRE(resolved.expanded.has_value());
    REQUIRE(leaves(resolved, "<l>-1.5</l>"));
}

TEST_CASE("a misspelled key under dotted access names the key and the keys that exist",
          "[eval_python]")
{
    const auto handle = std::make_shared<meios::evaluator_handle>(meios::python_evaluator{});
    const std::string document = std::string(header)
        + "<xacro:property name=\"config\" value=\"${xacro.load_yaml('limits.yaml')}\"/>"
        + "<xacro:property name=\"section\" value=\"${config['shoulder']}\"/>"
        + "<l>${section.lowre}</l></robot>";
    const outcome resolved = run(document, meios::eval_policy::fail, handle,
                                 "shoulder:\n  lower: -1.5\n  upper: 1.5\n");
    REQUIRE_FALSE(resolved.expanded.has_value());
    REQUIRE(resolved.reported.find("robot.xacro:1:") != std::string::npos);
    REQUIRE(resolved.reported.find("(expression_error)") != std::string::npos);
    REQUIRE(resolved.reported.find("key 'lowre' is not present") != std::string::npos);
    REQUIRE(resolved.reported.find("keys are: lower, upper") != std::string::npos);
}

TEST_CASE("a misspelled key under subscript fails exactly as it does under a dot", "[eval_python]")
{
    const auto handle = std::make_shared<meios::evaluator_handle>(meios::python_evaluator{});
    const std::string document = std::string(header)
        + "<xacro:property name=\"config\" value=\"${xacro.load_yaml('limits.yaml')}\"/>"
        + "<xacro:property name=\"section\" value=\"${config['shoulder']}\"/>"
        + "<l>${section['lowre']}</l></robot>";
    const outcome resolved = run(document, meios::eval_policy::fail, handle,
                                 "shoulder:\n  lower: -1.5\n  upper: 1.5\n");
    REQUIRE_FALSE(resolved.expanded.has_value());
    REQUIRE(resolved.reported.find("key 'lowre' is not present") != std::string::npos);
    REQUIRE(resolved.reported.find("keys are: lower, upper") != std::string::npos);
}

TEST_CASE("a mapping wider than the hint bound names six keys and counts the rest",
          "[eval_python]")
{
    const auto handle = std::make_shared<meios::evaluator_handle>(meios::python_evaluator{});
    const std::string document = std::string(header)
        + "<xacro:property name=\"config\" value=\"${xacro.load_yaml('limits.yaml')}\"/>"
        + "<l>${config.missing}</l></robot>";
    const outcome resolved = run(document, meios::eval_policy::fail, handle,
                                 "a: 1\nb: 2\nc: 3\nd: 4\ne: 5\nf: 6\ng: 7\nh: 8\n");
    REQUIRE_FALSE(resolved.expanded.has_value());
    REQUIRE(resolved.reported.find("keys are: a, b, c, d, e, f (+2 more)") != std::string::npos);
}

TEST_CASE("an ordinary string binding is never fabricated into a container", "[eval_python]")
{
    meios::eval_scope scope;
    scope.set("v", meios::value{ std::string("6") });
    const std::optional<std::string> got = evaluate("v + '0'", scope);
    REQUIRE(got);
    REQUIRE(*got == "60");
}

TEST_CASE("an authored literal-shaped property value stays a string under subscript",
          "[eval_python]")
{
    const auto handle = std::make_shared<meios::evaluator_handle>(meios::python_evaluator{});
    const std::string document = std::string(header)
        + "<xacro:property name=\"x\" value=\"[1, 2]\"/>"
        + "<l>${x[0]}</l></robot>";
    const outcome resolved = run(document, meios::eval_policy::fail, handle);
    REQUIRE(resolved.expanded.has_value());
    REQUIRE(leaves(resolved, "<l>[</l>"));
    REQUIRE_FALSE(leaves(resolved, "<l>1</l>"));
}

TEST_CASE("a non-finite real bound to a property stays a real", "[eval_python]")
{
    CHECK(renders_after(R"(<xacro:property name="a" value="${float('inf')}" lazy_eval="false"/>)", "${a + 1}", "inf"));
    CHECK(renders_after(R"(<xacro:property name="a" value="${-float('inf')}"/>)", "${a - 1}", "-inf"));
    CHECK(renders_after(R"(<xacro:property name="a" value="${float('nan')}"/>)", "${a != a}", "True"));
    CHECK(renders_after("", "${float('nan')}", "nan"));
}

TEST_CASE("a container holding non-finite reals crosses a property as a container", "[eval_python]")
{
    CHECK(renders_after(R"(<xacro:property name="c" value="${[float('inf'), 1]}" lazy_eval="false"/>)", "${c[0] + 1}", "inf"));
    CHECK(renders_after(R"(<xacro:property name="c" value="${[-float('inf')]}"/>)", "${c[0]}", "-inf"));
    CHECK(renders_after(R"(<xacro:property name="c" value="${ {'k': float('nan')} }"/>)", "${c['k'] != c['k']}", "True"));
    CHECK(renders_after("", "${[float('nan')][0]}", "nan"));
}

TEST_CASE("a yaml mapping holding an infinity keeps it across a property", "[eval_python]")
{
    const auto handle = std::make_shared<meios::evaluator_handle>(meios::python_evaluator{});
    const std::string document = std::string(header)
        + "<xacro:property name=\"config\" value=\"${xacro.load_yaml('limits.yaml')}\"/>"
        + "<xacro:property name=\"section\" value=\"${config['shoulder']}\"/>"
        + "<l>${section.max + 1}</l></robot>";
    const outcome resolved = run(document, meios::eval_policy::fail, handle, "shoulder:\n  max: .inf\n");
    REQUIRE(leaves(resolved, "<l>inf</l>"));
}

TEST_CASE("an authored property spelling a list of infinities stays a string", "[eval_python]")
{
    CHECK(renders_after(R"(<xacro:property name="x" value="[inf]"/>)", "${x[0]}", "["));
}

TEST_CASE("a date bound natively refuses at its expression rather than cross into Python as None", "[eval_python]")
{
    meios::eval_scope scope;
    scope.set("d", meios::value{ meios::detail::timestamp{ 2020, 1, 2, false, 0, 0, 0, 0, false, 0 } });
    tally counts;
    meios::log_sink_f sink{ std::ref(counts) };
    meios::source_stack sources;
    const auto handle = std::make_shared<meios::evaluator_handle>(meios::python_evaluator{});
    const expansion_result out = meios::expand(span_document("${d is None}"), scope, sources, "robot.xacro", meios::expansion_limits{},
                                               meios::eval_policy::skip, handle, sink);
    REQUIRE_FALSE(out.has_value());
    CHECK(counts.errors == 1);
    CHECK(counts.last.find("robot.xacro:1:") == 0);
    CHECK(counts.last.find("(expression_error)") != std::string::npos);
    CHECK(counts.last.find("a date or time") != std::string::npos);
}
