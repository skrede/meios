#include "native_expression_fixture.h"

#include <meios/xacro.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <string_view>

using native_expression_test::evaluate;
using native_expression_test::outcome;

namespace
{

bool names_eval_python(const outcome &ran)
{
    return !ran.messages.empty() && ran.messages.front().find("use eval-python") != std::string::npos;
}

}

TEST_CASE("a double-quoted literal reads as its text", "[native][string]")
{
    const outcome ran = evaluate("\"a\"");
    REQUIRE_FALSE(ran.failed);
    CHECK(ran.rendered == "a");
}

TEST_CASE("double-quoted literals concatenate as single-quoted ones do", "[native][string]")
{
    CHECK(evaluate("\"b\" + \"c\"").rendered == "bc");
    CHECK(evaluate("\"a\" + 'b'").rendered == "ab");
}

TEST_CASE("a double-quoted literal equals the single-quoted literal of the same characters", "[native][string]")
{
    CHECK(evaluate("\"x\" == 'x'").rendered == "True");
    CHECK(evaluate("\"x\" == 'y'").rendered == "False");
}

TEST_CASE("the other quote character is ordinary text inside a literal", "[native][string]")
{
    CHECK(evaluate("\"it's\"").rendered == "it's");
    CHECK(evaluate("'say \"hi\"'").rendered == "say \"hi\"");
}

TEST_CASE("a backslash in either quote style refuses as left to eval-python", "[native][string]")
{
    for(std::string_view spelling : {std::string_view("\"a\\nb\""), std::string_view("'a\\nb'")})
    {
        INFO("expression: " << spelling);
        const outcome ran = evaluate(spelling);
        REQUIRE(ran.failed);
        REQUIRE_FALSE(ran.codes.empty());
        CHECK(ran.codes.front() == meios::diagnostic_code::unsupported_expression);
        CHECK(names_eval_python(ran));
    }
}

TEST_CASE("an unterminated double-quoted literal refuses as an expression fault", "[native][string]")
{
    const outcome ran = evaluate("\"abc");
    REQUIRE(ran.failed);
    REQUIRE_FALSE(ran.codes.empty());
    CHECK(ran.codes.front() == meios::diagnostic_code::expression_error);
    REQUIRE_FALSE(ran.messages.empty());
    CHECK(ran.messages.front().find("unterminated string") != std::string::npos);
}
