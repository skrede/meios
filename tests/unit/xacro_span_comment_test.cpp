#include "meios/xacro/substitution_detail.h"

#include <meios/xacro.h>

#include <meios/io/source_stack.h>

#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/diagnostic_code.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <optional>
#include <string_view>

namespace
{

using expansion_result = meios::expected<meios::expansion, meios::expansion_error>;

const std::string head = "<robot name=\"p\" xmlns:xacro=\"http://www.ros.org/wiki/xacro\">\n"
                         "<xacro:property name=\"x\" value=\"v\"/>\n";

expansion_result expand_name(const std::string &name)
{
    const std::string document = head + "<link name=\"" + name + "\"/>\n</robot>";
    meios::log_sink_f silent{ [](auto &&...) {} };
    meios::source_stack sources{};
    meios::eval_scope scope;
    return meios::expand(document, scope, sources, "inline.xacro", meios::expansion_limits{}, meios::eval_policy::fail, {}, silent);
}

void require_renders(const std::string &name, std::string_view rendered)
{
    INFO("name " << name);
    const expansion_result out = expand_name(name);
    REQUIRE(out.has_value());
    CHECK(out->document.find("name=\"" + std::string(rendered) + '"') != std::string::npos);
}

}

TEST_CASE("a brace inside a comment closes the span the comment sits in", "[xacro][substitution][lexing]")
{
    CHECK_FALSE(meios::detail::exact_expression("${1 #'}'}").has_value());
    CHECK_FALSE(meios::detail::exact_expression("${1 #\"}\"}").has_value());
    CHECK(meios::detail::exact_expression("${1 #'}") == std::optional<std::string_view>("1 #'"));
    CHECK(meios::detail::exact_expression("${1 #{}") == std::optional<std::string_view>("1 #{"));
}

TEST_CASE("a newline ends a comment and the span runs on to its own closing brace", "[xacro][substitution][lexing]")
{
    CHECK(meios::detail::exact_expression("${(1 #'\n+ 2)}") == std::optional<std::string_view>("(1 #'\n+ 2)"));
    CHECK(meios::detail::exact_expression("${(1 #}\n+ 2)}") == std::nullopt);
}

TEST_CASE("a comment that reaches the end of the text leaves its span unterminated", "[xacro][substitution][lexing]")
{
    CHECK_FALSE(meios::detail::exact_expression("${1 #'").has_value());
    const expansion_result out = expand_name("${1 #");
    REQUIRE_FALSE(out.has_value());
    CHECK(out.error().code == meios::diagnostic_code::unterminated_substitution);
}

TEST_CASE("the core evaluator renders a span a comment's brace closes, and the text after the brace follows it",
          "[xacro][substitution][lexing]")
{
    require_renders("${1 #'}'}", "1'}");
    require_renders("${1 #&quot;}&quot;}", "1&quot;}");
    require_renders("${x #'}x'}", "vx'}");
    require_renders("${1 #'}", "1");
    require_renders("${(1 #'&#10;+ 2)}", "3");
}

TEST_CASE("the core evaluator reads a comment in an expression to the end of its line", "[xacro][substitution][lexing]")
{
    require_renders("${1 # }", "1");
    require_renders("${1 + 2 # c}_${1 #}", "3_1");
}

TEST_CASE("a comment alone leaves no expression and refuses as an empty span does", "[xacro][substitution][lexing]")
{
    const expansion_result alone = expand_name("${#}");
    const expansion_result empty = expand_name("${}");
    REQUIRE_FALSE(alone.has_value());
    REQUIRE_FALSE(empty.has_value());
    CHECK(alone.error().code == empty.error().code);
    CHECK(alone.error().loc.line == 3);
}

TEST_CASE("a hash inside a string literal opens no comment", "[xacro][substitution][lexing]")
{
    require_renders("${'#}'}", "#}");
    require_renders("${'a#'}b", "a#b");
    require_renders("${'#'}", "#");
}

TEST_CASE("a brace inside a string literal and a nested span still steer the span as before", "[xacro][substitution][lexing]")
{
    require_renders("${'a}b'}", "a}b");
    require_renders("${${'1 + 2'}}", "3");
}

TEST_CASE("an escaped quote inside a literal ends no literal, so the span closes at its own brace", "[xacro][substitution][lexing]")
{
    CHECK(meios::detail::exact_expression("${'it\\'s'}") == std::optional<std::string_view>("'it\\'s'"));
    CHECK(meios::detail::exact_expression("${\"a\\\"}\"}") == std::optional<std::string_view>("\"a\\\"}\""));
    CHECK_FALSE(meios::detail::exact_expression("${'a\\'}").has_value());
}

TEST_CASE("a backslash ending the text inside a literal leaves its span unterminated", "[xacro][substitution][lexing]")
{
    CHECK_FALSE(meios::detail::exact_expression("${'a\\").has_value());
    const expansion_result out = expand_name("${'a\\");
    REQUIRE_FALSE(out.has_value());
    CHECK(out.error().code == meios::diagnostic_code::unterminated_substitution);
}
