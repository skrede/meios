#include "list_probe.h"
#include "ceiling_probe.h"

#include <meios/xacro.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <cstddef>
#include <string_view>

using lists::resolve;
using lists::check_errors;
using lists::check_exhausts;
using lists::at_most_bytes;
using lists::at_most_elements;
using lists::check_unsupported;

namespace
{

constexpr std::string_view generator = "a generator expression is not read";
constexpr std::string_view nested    = "a nested 'for' in one comprehension is not read";
constexpr std::string_view unpacking = "unpacking in the 'for' of a comprehension is not read";

meios::evaluator_limits at_most_steps(std::size_t count)
{
    return meios::evaluator_limits{0, 0, 0, 0, count};
}

// The command's span may hold a closing brace, which ends an expression's.
ceiling::resolved command(std::string_view body, meios::eval_policy policy)
{
    const meios::evaluator_limits defaults;
    meios::detail::eval_session session(defaults);
    return ceiling::substitute("$(eval " + std::string(body) + ")", policy, session);
}

}

TEST_CASE("each comprehension form the built-in evaluator leaves unread refuses by its own name", "[native][list][comprehension]")
{
    check_unsupported({{"[a for a in xs for b in xs]", nested},
                       {"[[a for a in xs for b in xs] for c in xs]", nested},
                       {"[a for a, b in [[1, 2]]]", unpacking},
                       {"[a for (a, b) in [[1, 2]]]", unpacking},
                       {"[a for [a, b] in [[1, 2]]]", unpacking},
                       {"[a for a, in [[1]]]", unpacking},
                       {"[a for *a, b in [[1, 2]]]", unpacking},
                       {"[a for (a) in xs]", unpacking},
                       {"[1 for xs[0] in xs]", unpacking},
                       {"[1 for loaded[0].b in xs]", unpacking},
                       {"(x for x in xs)", generator},
                       {"max(x for x in xs)", generator},
                       {"[x for x in (y for y in xs)]", generator},
                       {"'%s' % (x for x in xs)", generator}});
}

TEST_CASE("an unread comprehension form refuses before anything is evaluated, in a branch not taken too", "[native][list][comprehension]")
{
    check_unsupported({{"1 if True else [a for a in xs for b in xs]", nested},
                       {"1 if True else [a for a, b in xs]", unpacking},
                       {"1 or max(x for x in xs)", generator},
                       {"1 / 0 + len([a for a in xs for b in xs])", nested},
                       {"[[a for a, b in xs] for x in []]", unpacking}});
}

TEST_CASE("a set or mapping comprehension refuses by name", "[native][list][comprehension]")
{
    for(std::string_view body : {"{x for x in [1]}", "{x: 1 for x in [1]}", "1 if True else {x for x in [1]}", "{[x][0] for x in [1]}"})
    {
        INFO("body: " << body);
        const ceiling::resolved out = command(body, meios::eval_policy::fail);
        CHECK_FALSE(out.survived);
        REQUIRE(out.messages.size() == 1);
        CHECK(out.messages.front().find("a set or mapping comprehension is not read") != std::string::npos);
        CHECK(command(body, meios::eval_policy::skip).text == "$(eval " + std::string(body) + ")");
    }
    const ceiling::resolved literal = command("{1}", meios::eval_policy::fail);
    REQUIRE(literal.messages.size() == 1);
    CHECK(literal.messages.front().find("comprehension") == std::string::npos);
}

TEST_CASE("a lexical failure, a lambda and a tuple beside a comprehension keep their own refusals", "[native][list][comprehension]")
{
    check_unsupported({{"(lambda: [x for x in xs for y in xs])()", "a lambda"}, {"[x for x in xs if 'a' 'b']", "side by side"}, {"[(1, x) for x in xs]", "a tuple"}, {"[x for x in (1, 2)]", "a tuple"}});
    for(std::string_view unterminated : {"[x for x in 'a", "[x for x in [1] if 'a", "['a for x in [1]]"})
    {
        const meios::evaluator_limits defaults;
        meios::detail::eval_session session(defaults);
        const ceiling::outcome out = ceiling::evaluate(unterminated, session);
        INFO(unterminated << " -> " << (out.messages.empty() ? "" : out.messages.front()));
        CHECK(out.kind == meios::eval_failure_kind::error);
        REQUIRE(out.messages.size() == 1);
        CHECK(out.messages.front().find("unterminated string") != std::string::npos);
    }
}

TEST_CASE("text Python reads as no comprehension is an error, whether or not an item is visited", "[native][list][comprehension]")
{
    check_errors({{"[for x in xs]", "'for'"}, {"[x for x xs]", "'xs'"}, {"[x for x [1]]", "'for'"}, {"[x for x, y]", "'for'"}, {"[x for x in]", "']'"}, {"[x for x in xs if]", "']'"}, {"[x, 1 for x in xs]", "'for'"},
                  {"[x for x in xs, 1]", "','"}, {"[x for x in [],]", "','"}, {"[x for 1 in xs]", "'for'"}, {"[x for class in xs]", "'for'"}, {"xs[x for x in xs]", "'for'"},
                  {"[x if 1 for x in []]", "'for'"}, {"[x else 1 for x in []]", "'for'"}, {"[x for x in [] if 1 else 2]", "'else'"}, {"[x = 1 for x in []]", "'for'"},
                  {"1 if True else [x for x in xs, 1]", "','"}, {"[x for x in xs", "close the comprehension"}, {"[x for x in xs)", "close the comprehension"}});
}

TEST_CASE("a loop is charged a step for each item and refuses at the step ceiling", "[native][list][comprehension]")
{
    check_exhausts("[0 for a in [0] * 2000 if 0]", at_most_steps(2000), "evaluation step");
    check_exhausts("[0 for a in [0] * 300 if [0 for b in [0] * 300 if 0]]", at_most_steps(90'000), "evaluation step");
    CHECK(resolve("len([0 for a in [0] * 300 if 0])", meios::eval_policy::fail, at_most_steps(90'000)).text == "0");
}

TEST_CASE("a kept element is charged its place and its bytes, and a discarded one neither", "[native][list][comprehension]")
{
    check_exhausts("[x for x in xs]", at_most_elements(3), "collection element");
    CHECK(resolve("[x for x in xs if x > 1]", meios::eval_policy::fail, at_most_elements(3)).text == "[2, 3, 4]");
    check_exhausts("1 if [s for a in xs] else 2", at_most_bytes(399), "byte");
    CHECK(resolve("1 if [s for a in xs if a > 1] else 2", meios::eval_policy::fail, at_most_bytes(399)).survived);
}

TEST_CASE("text read again for each item is charged a step per thousand bytes", "[native][list][comprehension]")
{
    const std::string literal = "'" + std::string(50'000, 'x') + "'";
    check_exhausts("len([0 for a in xs if " + literal + " is None])", at_most_steps(200), "evaluation step");
    CHECK(resolve("len([0 for a in xs if 'x' is None])", meios::eval_policy::fail, at_most_steps(200)).survived);
}

TEST_CASE("a search in text is charged for the places its pattern can start", "[native][list][comprehension]")
{
    check_exhausts("('a' * 400000 + 'b') in 'a' * 900000", {}, "evaluation step");
    CHECK(resolve("'ab' in 'a' * 900000").text == "False");
}
