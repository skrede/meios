#include "eval_python_fixture.h"

#include <meios/xacro/container_marker.h>

#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <string>
#include <utility>
#include <optional>
#include <string_view>

namespace
{

outcome expand_body(std::string_view body)
{
    const auto handle = std::make_shared<meios::evaluator_handle>(meios::python_evaluator{});
    return run(std::string(header) + std::string(body) + "</robot>", meios::eval_policy::fail, handle);
}

bool holds_no_control_byte(const std::string &document)
{
    for(char one : document)
        if(static_cast<unsigned char>(one) < 0x09)
            return false;
    return true;
}

bool renders_clean(std::string_view body, std::string_view span)
{
    INFO(body);
    const outcome resolved = expand_body(body);
    REQUIRE(resolved.expanded.has_value());
    INFO(resolved.expanded->document);
    CHECK(holds_no_control_byte(resolved.expanded->document));
    return leaves(resolved, span);
}

bool takes(std::string_view condition)
{
    const std::string body = "<xacro:if value=\"" + std::string(condition) + "\"><l>taken</l></xacro:if>";
    return renders_clean(body, "<l>taken</l>");
}

}

TEST_CASE("a condition over a non-finite real takes its body", "[eval_python][nonfinite]")
{
    CHECK(takes("${1e999}"));
    CHECK(takes("${-1e999}"));
    CHECK(takes("${float('nan')}"));
    const std::string body = R"(<xacro:unless value="${1e999}"><l>taken</l></xacro:unless><l>after</l>)";
    CHECK(renders_clean(body, "<l>after</l>"));
    CHECK_FALSE(renders_clean(body, "<l>taken</l>"));
}

TEST_CASE("a condition over the string spelling of an infinity is not a boolean", "[eval_python][nonfinite]")
{
    const outcome resolved = expand_body(R"(<xacro:if value="${str(1e999)}"><l>taken</l></xacro:if>)");
    REQUIRE_FALSE(resolved.expanded.has_value());
    CHECK(resolved.reported.find("which is not a boolean") != std::string::npos);
}

TEST_CASE("a non-finite real writes its spelling in an attribute and in mixed text", "[eval_python][nonfinite]")
{
    CHECK(renders_clean(R"(<l a="${1e999}"/>)", R"(a="inf")"));
    CHECK(renders_clean(R"(<l a="${float('nan')}"/>)", R"(a="nan")"));
    CHECK(renders_clean(R"(<l a="l${1e999}"/>)", R"(a="linf")"));
    CHECK(renders_clean(R"(<l a="l${-1e999}x"/>)", R"(a="l-infx")"));
    CHECK(renders_clean("<l>l${1e999}</l>", "<l>linf</l>"));
    CHECK(renders_clean("<l>${float('nan')} ${-1e999}</l>", "<l>nan -inf</l>"));
}

TEST_CASE("a property bound to a non-finite real is taken by a condition and compares as a real", "[eval_python][nonfinite]")
{
    const std::pair<std::string_view, std::string_view> declared[] = {
            {R"(<xacro:property name="p" value="${1e999}" lazy_eval="false"/>)", "eager"},
            {R"(<xacro:property name="p" value="${1e999}"/>)", "lazy"},
    };
    for(const std::pair<std::string_view, std::string_view> &one : declared)
    {
        INFO(one.second);
        const std::string body = std::string(one.first) + R"(<xacro:if value="${p}"><l>taken</l></xacro:if><l a="${p > 0}" b="${p}" c="l${p}"/>)";
        CHECK(renders_clean(body, "<l>taken</l>"));
        CHECK(renders_clean(body, R"(a="True" b="inf" c="linf")"));
    }
}

TEST_CASE("a macro parameter passed a non-finite real is taken by a condition", "[eval_python][nonfinite]")
{
    const std::string body = R"(<xacro:macro name="m" params="v"><xacro:if value="${v}"><l>taken</l></xacro:if><l a="${v}"/></xacro:macro><xacro:m v="${-1e999}"/>)";
    CHECK(renders_clean(body, "<l>taken</l>"));
    CHECK(renders_clean(body, R"(a="-inf")"));
}

TEST_CASE("a container holding non-finite reals still crosses a property", "[eval_python][nonfinite]")
{
    const std::string body = R"(<xacro:property name="c" value="${[1e999, float('nan')]}"/><l a="${c[0]}" b="${c}"/>)";
    CHECK(renders_clean(body, R"(a="inf" b="[inf, nan]")"));
}

TEST_CASE("a non-finite marker already in a binding is read as a real", "[eval_python][nonfinite]")
{
    meios::eval_scope scope;
    scope.set("x", meios::value{ meios::detail::nonfinite_marker + std::string("-inf") });
    const std::optional<std::string> got = evaluate("x < 0 and x * 0 != x * 0", scope);
    REQUIRE(got);
    CHECK(*got == "True");
}

TEST_CASE("a forged non-finite marker in element text is erased on the way out", "[eval_python][nonfinite]")
{
    CHECK(renders_clean("<l>" + std::string(1, meios::detail::nonfinite_marker) + "inf</l>", "<l>inf</l>"));
    const outcome refused = expand_body("<l>&#x4;inf</l>");
    REQUIRE_FALSE(refused.expanded.has_value());
    CHECK(refused.expanded.error().code == meios::diagnostic_code::xacro_parse_error);
}
