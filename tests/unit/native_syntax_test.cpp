#include "syntax_probe.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <string_view>

using syntax_probe::loads;
using syntax_probe::refused;
using syntax_probe::quoted_at;

TEST_CASE("a malformed tail refuses whichever way the condition goes", "[native][syntax]")
{
    const probe::outcome taken = probe::evaluate("1 if True else 2 3");

    CHECK(refused(taken));
    CHECK(refused(probe::evaluate("1 if False else 2 3")));
    REQUIRE_FALSE(taken.messages.empty());
    CHECK(taken.messages.front().find("'3'") != std::string::npos);
}

TEST_CASE("a malformed tail refuses whichever way a boolean operand decides", "[native][syntax]")
{
    CHECK(refused(probe::evaluate("True or 1 3")));
    CHECK(refused(probe::evaluate("False or 1 3")));
    CHECK(refused(probe::evaluate("False and 1 3")));
    CHECK(refused(probe::evaluate("True and 1 3")));
}

TEST_CASE("a malformed conditional refuses inside a call argument", "[native][syntax]")
{
    CHECK(refused(probe::evaluate("max(1 if True else 2 3, 5)")));
}

TEST_CASE("an adjacency the parser already refused still refuses", "[native][syntax]")
{
    CHECK(refused(probe::evaluate("1 + 2 3")));
    CHECK(refused(probe::evaluate("(1 if True else 2) 3")));
}

TEST_CASE("an operator standing where an operand belongs refuses", "[native][syntax]")
{
    const probe::outcome doubled = probe::evaluate("1 if True else 2 * * 2");

    CHECK(refused(doubled));
    REQUIRE_FALSE(doubled.messages.empty());
    CHECK(doubled.messages.front().find("'*'") != std::string::npos);
    CHECK(refused(probe::evaluate("(1+ if False else 2")));
    CHECK(refused(probe::evaluate("1 2 if False else 3")));
}

TEST_CASE("an expression ending where an operand belongs refuses", "[native][syntax]")
{
    const probe::outcome dangling = probe::evaluate("1 if True else 2 +");

    CHECK(refused(dangling));
    REQUIRE_FALSE(dangling.messages.empty());
    CHECK(dangling.messages.front().find("ends where an operand is expected") != std::string::npos);
    CHECK(refused(probe::evaluate("False and 1 +")));
    CHECK(refused(probe::evaluate("1 if True else")));
    CHECK(refused(probe::evaluate("False and (")));
    CHECK(refused(probe::evaluate("False and")));
    CHECK(refused(probe::evaluate("False and 1 2")));
}

TEST_CASE("an adjacency the parser names better is left to the parser", "[native][syntax]")
{
    const probe::outcome no_else  = probe::evaluate("1 if True");
    const probe::outcome no_first = probe::evaluate("if True else 1");
    const probe::outcome empty    = probe::evaluate("");
    const probe::outcome text     = probe::evaluate("-cfg");

    REQUIRE_FALSE(no_else.messages.empty());
    CHECK(no_else.messages.front().find("expected 'else' in conditional") != std::string::npos);
    REQUIRE_FALSE(no_first.messages.empty());
    CHECK(no_first.messages.front().find("'if'") != std::string::npos);
    CHECK_FALSE(empty.messages.empty());
    CHECK(text.kind == meios::eval_failure_kind::error);
    REQUIRE(text.messages.size() == 1);
    CHECK(text.messages.front().find("no arithmetic meaning") != std::string::npos);
}

TEST_CASE("a well-formed expression still evaluates", "[native][syntax]")
{
    CHECK(probe::evaluate("1 if True else 2").rendered == "1");
    CHECK(probe::evaluate("1 if False else 2").rendered == "2");
    CHECK(probe::evaluate("xacro.load_yaml(bare_file)['length']").rendered == "0.12");
    CHECK(probe::evaluate("full['radius' if True else 'length']").rendered == "0.06");
    CHECK(probe::evaluate("max(1, 2 if False else 5)").rendered == "5");
    CHECK(probe::evaluate("2 ** -1").rendered == "0.5");
    CHECK(probe::evaluate("not not True").rendered == "True");
    CHECK(probe::evaluate("-(4-1)").rendered == "-3");
    CHECK(probe::evaluate("'radius' in cfg").rendered == "False");
}

TEST_CASE("a syntax refusal is terminal under every evaluation policy", "[native][syntax]")
{
    for(meios::eval_policy policy : {meios::eval_policy::fail, meios::eval_policy::warn, meios::eval_policy::skip})
    {
        CHECK_FALSE(loads("${1 if True else 2 3}", policy));
        CHECK(loads("${1 if True else 2}", policy));
    }
}

// The parse stops at the first unsupported construct: a fault after it is never reached, one before it is terminal.
TEST_CASE("an unsupported construct ahead of a malformed literal leaves the span as written under a lenient policy", "[native][syntax]")
{
    for(const std::string expression : {"1j + 07", "1j + 1_", "a.b + 07"})
    {
        INFO("expression: " << expression);
        const std::string body = "<m v=\"${" + expression + "}\"/>";
        for(meios::eval_policy policy : {meios::eval_policy::skip, meios::eval_policy::warn})
        {
            const auto expanded = syntax_probe::load_under(body, policy);
            REQUIRE(expanded.has_value());
            CHECK(expanded->document.find("v=\"${" + expression + "}\"") != std::string::npos);
        }
        const auto strict = syntax_probe::load_under(body, meios::eval_policy::fail);
        REQUIRE_FALSE(strict.has_value());
        CHECK(strict.error().code == meios::diagnostic_code::unsupported_expression);
    }
    for(meios::eval_policy policy : {meios::eval_policy::fail, meios::eval_policy::warn, meios::eval_policy::skip})
    {
        const auto expanded = syntax_probe::load_under("<m v=\"${07 + 1j}\"/>", policy);
        REQUIRE_FALSE(expanded.has_value());
        CHECK(expanded.error().code == meios::diagnostic_code::expression_error);
    }
}

// This evaluator reads no mapping literal, so the scan leaves one to the parser, which parses only the branch taken;
// settling its verdict in the scan would re-encode the parser's grammar.
TEST_CASE("a construct the parser owns keeps its own verdict whichever way the decision goes", "[native][syntax]")
{
    CHECK(probe::evaluate("1 if True else {1: 2}").rendered == "1");
    CHECK(probe::evaluate("1 if True else [3]").rendered == "1");
    CHECK(probe::evaluate("(1 if False else [3])[0]").rendered == "3");
    CHECK(probe::evaluate("True or {1: 2}").rendered == "True");
    // A refused disjunction yields no value and so renders the null spelling; the failure flag,
    // not that spelling, is what marks a refusal here.
    CHECK(probe::evaluate("False or {1: 2}").rendered == "None");
    for(const quoted_at &owned : {quoted_at{"1 if False else {1: 2}", "'{'"}, quoted_at{"False or {1: 2}", "'{'"}})
    {
        INFO("expression: " << owned.text);
        const probe::outcome ran = probe::evaluate(owned.text);
        CHECK(ran.failed);
        REQUIRE_FALSE(ran.messages.empty());
        CHECK(ran.messages.front().find("unsupported expression at " + std::string(owned.lexeme)) != std::string::npos);
    }
}

// Each refuses as unsupported rather than as a fault, the mapping literal as a construct and the list as a value with no
// text, so a lenient policy may leave the span verbatim; the strict policy is where the refusal fails the load.
TEST_CASE("a container written in a substitution span still refuses", "[native][syntax]")
{
    CHECK_FALSE(loads("${ {'a': 1} }", meios::eval_policy::fail));
    CHECK_FALSE(loads("${[1, 2]}", meios::eval_policy::fail));
    for(meios::eval_policy policy : {meios::eval_policy::fail, meios::eval_policy::warn, meios::eval_policy::skip})
    {
        CHECK(loads("${dict(a=1)['a']}", policy));
        CHECK(loads("${[1, 2][0]}", policy));
    }
}

TEST_CASE("an integer literal other than zero written with a leading zero refuses", "[native][syntax]")
{
    for(std::string_view literal : {"007", "010", "0099999999999999999999", "-007"})
    {
        INFO("literal: " << literal);
        const auto expanded = syntax_probe::load_under("${" + std::string(literal) + "}", meios::eval_policy::fail);
        REQUIRE_FALSE(expanded.has_value());
        CHECK(expanded.error().code == meios::diagnostic_code::expression_error);
        CHECK(expanded.error().message.find("leading zero") != std::string::npos);
        CHECK(expanded.error().message.find(std::string(literal.substr(literal.starts_with('-') ? 1 : 0))) != std::string::npos);
    }
}

TEST_CASE("a zero, a real and literal text keep their reading beside a leading zero", "[native][syntax]")
{
    CHECK(probe::evaluate("0").rendered == "0");
    CHECK(probe::evaluate("00").rendered == "0");
    CHECK(probe::evaluate("007.5").rendered == "7.5");
    CHECK(probe::evaluate("00e1").rendered == "0.0");
    const auto expanded = syntax_probe::load_under("<xacro:property name=\"p\" value=\"007\"/><m v=\"${p}\"/>", meios::eval_policy::fail);
    REQUIRE(expanded.has_value());
    CHECK(expanded->document.find("v=\"7\"") != std::string::npos);
}
