#include "eval_python_fixture.h"

#include "../marker_spelling.h"

#include <meios/xacro/container_marker.h>

#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <string>
#include <utility>
#include <optional>
#include <string_view>

namespace
{

outcome expand_body(std::string_view body, std::optional<std::string> yaml = std::nullopt)
{
    const auto handle = std::make_shared<meios::evaluator_handle>(meios::python_evaluator{});
    return run(std::string(header) + std::string(body) + "</robot>", meios::eval_policy::fail, handle, std::move(yaml));
}

bool holds_no_control_byte(const std::string &document)
{
    for(char one : document)
        if(static_cast<unsigned char>(one) < 0x09)
            return false;
    return true;
}

bool renders(std::string_view body, std::string_view span, std::optional<std::string> yaml = std::nullopt)
{
    INFO(body);
    const outcome resolved = expand_body(body, std::move(yaml));
    REQUIRE(resolved.expanded.has_value());
    INFO(resolved.expanded->document);
    CHECK(holds_no_control_byte(resolved.expanded->document));
    return leaves(resolved, span);
}

std::string both_tags(std::string_view condition)
{
    const std::string value(condition);
    return "<xacro:if value=\"" + value + "\"><l>if</l></xacro:if><xacro:unless value=\"" + value
        + "\"><l>unless</l></xacro:unless><l>after</l>";
}

void takes(std::string_view bound, std::string_view condition)
{
    const std::string body = std::string(bound) + both_tags(condition);
    CHECK(renders(body, "<l>if</l>"));
    CHECK_FALSE(renders(body, "<l>unless</l>"));
}

void skips(std::string_view bound, std::string_view condition)
{
    const std::string body = std::string(bound) + both_tags(condition);
    CHECK_FALSE(renders(body, "<l>if</l>"));
    CHECK(renders(body, "<l>unless</l>"));
    CHECK(renders(body, "<l>after</l>"));
}

constexpr std::string_view two_containers = R"(<xacro:property name="a" value="${[]}"/><xacro:property name="b" value="${[1]}"/>)";

void refuses_as_no_boolean(std::string_view body)
{
    INFO(body);
    const outcome resolved = expand_body(std::string(two_containers) + std::string(body));
    INFO(resolved.reported);
    REQUIRE_FALSE(resolved.expanded.has_value());
    CHECK(resolved.reported.find("(xacro_structural_error)") != std::string::npos);
    CHECK(resolved.reported.find("which is not a boolean") != std::string::npos);
}

std::string around(std::string_view tag, std::string_view condition)
{
    const std::string name(tag);
    return "<xacro:" + name + " value=\"" + std::string(condition) + "\"><l>taken</l></xacro:" + name + ">";
}

}

TEST_CASE("a condition over a property bound to the difference of two sets takes the set's truth",
          "[eval_python][container_truth]")
{
    skips(R"(<xacro:property name="u" value="${python.set(['a']) - python.set(['a'])}"/>)", "${u}");
    takes(R"(<xacro:property name="u" value="${python.set(['a', 'b']) - python.set(['a'])}"/>)", "${u}");
}

TEST_CASE("a condition over an empty container skips its body and over a non-empty one takes it",
          "[eval_python][container_truth]")
{
    for(const std::string_view empty : {"${[]}", "${()}", "${dict()}", "${python.set()}"})
        skips("", empty);
    for(const std::string_view held : {"${[0]}", "${(0,)}", "${dict(a=0)}", "${python.set([0])}"})
        takes("", held);
}

TEST_CASE("a macro parameter passed a container is read by its truth in a condition", "[eval_python][container_truth]")
{
    const std::string macro = R"(<xacro:macro name="m" params="s"><xacro:if value="${s}"><l>taken</l></xacro:if></xacro:macro>)";
    CHECK_FALSE(renders(macro + R"(<xacro:m s="${[]}"/><l>after</l>)", "<l>taken</l>"));
    CHECK(renders(macro + R"(<xacro:m s="${[0]}"/>)", "<l>taken</l>"));
}

TEST_CASE("a condition over a loaded mapping or sequence takes its truth", "[eval_python][container_truth]")
{
    const std::string loaded = R"(<xacro:property name="c" value="${xacro.load_yaml('limits.yaml')}"/>)";
    const std::string body = loaded + both_tags("${c}");
    for(const char *empty : {"{}", "[]"})
        CHECK(renders(body, "<l>unless</l>", empty));
    for(const char *held : {"a: 0", "[0]"})
        CHECK(renders(body, "<l>if</l>", held));
}

TEST_CASE("a property's remove and lazy_eval and an include's optional read a container's truth",
          "[eval_python][container_truth]")
{
    const std::string defined = R"(<xacro:property name="p" value="1"/>)";
    CHECK(renders(defined + R"(<xacro:property name="p" remove="${[]}"/><l a="${p}"/>)", R"(a="1")"));
    const outcome removed = expand_body(defined + R"(<xacro:property name="p" remove="${[0]}"/><l a="${p}"/>)");
    REQUIRE_FALSE(removed.expanded.has_value());
    CHECK(removed.reported.find("name 'p' is not defined") != std::string::npos);
    const std::string lazy = R"(<xacro:property name="q" value="1"/><xacro:property name="p" value="${q}" lazy_eval=")";
    const std::string read = R"("/><xacro:property name="q" value="2"/><l a="${p}"/>)";
    CHECK(renders(lazy + "${[]}" + read, R"(a="1")"));
    CHECK(renders(lazy + "${[0]}" + read, R"(a="2")"));
    const std::string include = R"(<xacro:include filename="meios_absent_include.xacro" optional=")";
    CHECK(renders(include + R"(${[0]}"/><l>after</l>)", "<l>after</l>"));
    const outcome refused = expand_body(include + R"(${[]}"/>)");
    REQUIRE_FALSE(refused.expanded.has_value());
    CHECK(refused.reported.find("unresolved_include") != std::string::npos);
}

TEST_CASE("a forged marker around an empty display leaves text a condition refuses", "[eval_python][container_truth]")
{
    const std::string forged(1, meios::detail::plain_container_marker);
    const outcome resolved = expand_body(R"(<xacro:if value=")" + forged + "[]" + forged + R"("><l>taken</l></xacro:if>)");
    REQUIRE_FALSE(resolved.expanded.has_value());
    INFO(resolved.reported);
    CHECK(resolved.reported.find("which is not a boolean") != std::string::npos);
    CHECK(holds_no_control_byte(resolved.reported));
}

TEST_CASE("a forged marker written as a character reference refuses at read", "[eval_python][container_truth]")
{
    const std::string forged = marker::as_referenced(meios::detail::plain_container_marker);
    const outcome refused    = expand_body(R"(<xacro:if value=")" + forged + "[]" + forged + R"("><l>taken</l></xacro:if>)");
    REQUIRE_FALSE(refused.expanded.has_value());
    CHECK(refused.expanded.error().code == meios::diagnostic_code::xacro_parse_error);
    CHECK(holds_no_control_byte(refused.reported));
}

TEST_CASE("a condition over text joining several container spans refuses as not a boolean",
          "[eval_python][container_truth]")
{
    for(const std::string_view tag : {"if", "unless"})
        for(const std::string_view joined : {"${a}${b}", "${a} ${b}", "${a}x${b}", "${a} == ${b}", "${a}${a}", "${b} == ${b}"})
            refuses_as_no_boolean(around(tag, joined));
    refuses_as_no_boolean(R"(<xacro:property name="c" value="${a}${b}"/>)" + around("if", "${c}"));
    const std::string macro = R"(<xacro:macro name="m" params="s">)" + around("if", "${s}") + "</xacro:macro>";
    refuses_as_no_boolean(macro + R"(<xacro:m s="${a}${b}"/>)");
    takes(two_containers, "${a + b}");
    skips(two_containers, "${a == b}");
}

TEST_CASE("a property's remove and lazy_eval and an include's optional refuse text joining several container spans",
          "[eval_python][container_truth]")
{
    refuses_as_no_boolean(R"(<xacro:property name="p" value="1"/><xacro:property name="p" remove="${a}${a}"/><l a="${p}"/>)");
    refuses_as_no_boolean(R"(<xacro:property name="q" value="1"/><xacro:property name="p" value="${q}" lazy_eval="${a}${b}"/><l a="${p}"/>)");
    refuses_as_no_boolean(R"(<xacro:include filename="meios_absent_include.xacro" optional="${b}${b}"/>)");
}
