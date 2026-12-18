#include "syntax_probe.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <string_view>

namespace
{

constexpr meios::eval_policy policies[] = { meios::eval_policy::fail, meios::eval_policy::warn, meios::eval_policy::skip };

struct worded
{
    std::string_view text;
    std::string_view message;
};

// The attribute stands on the document's third line.
std::string on_third_line(std::string_view expression)
{
    return "\n\n<m v=\"${" + std::string(expression) + "}\"/>";
}

}

TEST_CASE("malformed text in a part nothing evaluates refuses at its line under every policy", "[native][syntax]")
{
    for(std::string_view expression : { "2 if True else (1]", "[1 if 0 else 2", "2 if True else 3)", "False and (.l)",
                                        "True or (1 + not 2)", "(x[]) if False else 2", "[1 < not 2 for x in []]",
                                        "2 if True else (1 if 0)", "1 if 1 else 2 else 3" })
        for(meios::eval_policy policy : policies)
        {
            INFO("expression: " << expression << ", policy " << static_cast<int>(policy));
            const auto expanded = syntax_probe::load_under(on_third_line(expression), policy);
            REQUIRE_FALSE(expanded.has_value());
            CHECK(expanded.error().code == meios::diagnostic_code::expression_error);
            CHECK(expanded.error().loc.line == 3);
        }
}

TEST_CASE("an unclosed bracket past a character the evaluator does not read refuses at its line under every policy", "[native][syntax]")
{
    for(meios::eval_policy policy : policies)
    {
        INFO("policy " << static_cast<int>(policy));
        const auto expanded = syntax_probe::load_under(on_third_line("2 if True else (a @ b"), policy);
        REQUIRE_FALSE(expanded.has_value());
        CHECK(expanded.error().code == meios::diagnostic_code::expression_error);
        CHECK(expanded.error().loc.line == 3);
    }
}

TEST_CASE("an operator the evaluator does not read in a part nothing evaluates still renders", "[native][syntax]")
{
    for(meios::eval_policy policy : policies)
    {
        INFO("policy " << static_cast<int>(policy));
        const auto expanded = syntax_probe::load_under(on_third_line("2 if True else a @ b"), policy);
        REQUIRE(expanded.has_value());
        CHECK(expanded->document.find("v=\"2\"") != std::string::npos);
    }
}

TEST_CASE("an undefined name in a part nothing evaluates still renders", "[native][syntax]")
{
    for(meios::eval_policy policy : policies)
    {
        INFO("policy " << static_cast<int>(policy));
        const auto untaken = syntax_probe::load_under(on_third_line("undefined_x if False else 2"), policy);
        const auto unrun   = syntax_probe::load_under(on_third_line("[undefined_x for x in []]"), policy);
        REQUIRE(untaken.has_value());
        CHECK(untaken->document.find("v=\"2\"") != std::string::npos);
        REQUIRE(unrun.has_value());
        CHECK(unrun->document.find("v=\"[]\"") != std::string::npos);
    }
}

TEST_CASE("a loop binding no name refuses as malformed under the lenient policies too", "[native][syntax]")
{
    for(meios::eval_policy policy : policies)
    {
        const auto expanded = syntax_probe::load_under(on_third_line("[0 for for d in [1]]"), policy);
        REQUIRE_FALSE(expanded.has_value());
        CHECK(expanded.error().code == meios::diagnostic_code::expression_error);
        CHECK(expanded.error().message.find("unexpected 'for'") != std::string::npos);
    }
}

// The messages are those this evaluator gave the same text where the parser reached it before the walk refused it.
TEST_CASE("a fault in a taken position keeps the message the parser gave it", "[native][syntax]")
{
    for(const worded &taken : { worded{ "(1]", "expected ')'" },
                                worded{ "[1)", "expected ']' to close the list" },
                                worded{ "max(1", "expected ')' after arguments" },
                                worded{ "y[1", "expected ']' after a subscript key" },
                                worded{ "1)", "unexpected trailing tokens in expression" },
                                worded{ "1 if True", "expected 'else' in conditional" },
                                worded{ "(1 if 0]", "expected 'else' in conditional" },
                                worded{ "1 else 2", "unexpected trailing tokens in expression" },
                                worded{ ".l", "unsupported expression at '.' — use eval-python" },
                                worded{ "x[]", "unsupported expression at ']' — use eval-python" },
                                worded{ "1 + not 2", "unsupported expression at 'not' — use eval-python" },
                                worded{ "[1 if 0 for a in b]", "unexpected 'for' in expression" },
                                worded{ "[0 for 1 in [1]]", "unexpected 'for' in expression" } })
    {
        INFO("expression: " << taken.text);
        const probe::outcome ran = probe::evaluate(taken.text);
        CHECK(ran.kind == meios::eval_failure_kind::error);
        REQUIRE(ran.messages.size() == 1);
        CHECK(ran.messages.front() == taken.message);
    }
}

TEST_CASE("a malformed literal keeps its own diagnostic ahead of a fault the walk finds", "[native][syntax]")
{
    const probe::outcome ran = probe::evaluate("2 if True else (07");

    CHECK(ran.kind == meios::eval_failure_kind::error);
    REQUIRE(ran.messages.size() == 1);
    CHECK(ran.messages.front().find("leading zero") != std::string::npos);
}
