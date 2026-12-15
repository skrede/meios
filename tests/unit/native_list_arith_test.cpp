#include "list_probe.h"

#include <meios/xacro.h>

#include <catch2/catch_test_macros.hpp>

#include <limits>
#include <string>
#include <cstddef>

using lists::resolve;
using lists::check_errors;
using lists::check_renders;
using lists::check_exhausts;
using lists::at_most_bytes;
using lists::at_most_elements;

TEST_CASE("two lists join in the order they are written", "[native][list_arith]")
{
    check_renders({{"[1] + [2]", "[1, 2]"}, {"[2] + [1] + xs[:1]", "[2, 1, 1]"}, {"[] + []", "[]"}, {"xs[:2] + xs[2:] == xs", "True"}, {"'a b'.split() + ['c']", "['a', 'b', 'c']"},
                   {"[1] + [2] in [[1, 2]]", "True"}, {"xs", "[1, 2, 3, 4]"}});
}

TEST_CASE("a list repeats by a whole number written on either side", "[native][list_arith]")
{
    check_renders({{"[1, 2] * 2", "[1, 2, 1, 2]"}, {"2 * [1, 2]", "[1, 2, 1, 2]"}, {"[1] * True", "[1]"}, {"[1] + [2] * 2", "[1, 2, 2]"}, {"[[1]] * 2", "[[1], [1]]"}});
}

TEST_CASE("a count at or below zero, and any count of an empty list, give the empty list", "[native][list_arith]")
{
    check_renders({{"[1] * 0", "[]"}, {"[1] * -1", "[]"}, {"[1] * False", "[]"}, {"[1] * -9223372036854775808", "[]"}, {"[] * 9223372036854775807", "[]"}, {"3 if [1] * 0 else 4", "4"}});
}

TEST_CASE("a list joins with nothing but a list", "[native][list_arith]")
{
    check_errors({{"[1] + 'a'", "not with a sequence"}, {"'a' + [1]", "not with a sequence"}, {"[1] + 1", "not with an integer"}, {"1.5 + [1]", "not with a real"},
                  {"[1] + dict()", "not with a mapping"}, {"None + [1]", "not with a null"}, {"[1] - [1]", "no arithmetic meaning"}});
}

TEST_CASE("a list repeats by nothing but a whole number", "[native][list_arith]")
{
    check_errors({{"[1] * 2.0", "a list repeats only by an integer count, not by a real"}, {"None * [1]", "not by a null"}, {"[1] * [2]", "not by a sequence"},
                  {"[1] * 'a'", "not by a sequence"}, {"[0] * 10**30", "past 64 bits"}, {"[] * 10**30", "past 64 bits"}});
}

TEST_CASE("a joined or repeated list past the element ceiling refuses before it is built", "[native][list_arith]")
{
    check_exhausts("xs + xs", at_most_elements(7), "collection element");
    check_exhausts("xs * 2", at_most_elements(7), "collection element");
    CHECK(resolve("1 if xs * 2 else 2", meios::eval_policy::fail, at_most_elements(8)).survived);
    check_exhausts("[0] * 9223372036854775807", {}, "collection element");
    check_exhausts("xs * 9223372036854775807", {}, "collection element");
}

// The list itself keeps one copy of the 100-byte text and the result three more.
TEST_CASE("a joined or repeated list is charged the text each copy holds", "[native][list_arith]")
{
    check_exhausts("1 if [s] * 3 else 2", at_most_bytes(399), "byte");
    CHECK(resolve("1 if [s] * 3 else 2", meios::eval_policy::fail, at_most_bytes(500)).survived);
    check_exhausts("1 if [s] + [s] else 2", at_most_bytes(399), "byte");
    check_exhausts("1 if [s] * 9223372036854775807 else 2", meios::evaluator_limits{0, 0, 0, 0, 0, 0, 0, 0, 0, 0, std::numeric_limits<std::size_t>::max()}, "byte");
}

TEST_CASE("a repeated integer past 64 bits is charged the digits each copy holds", "[native][list_arith]")
{
    check_exhausts("1 if [10**4000] * 50000 else 2", {}, "byte");
    CHECK(resolve("1 if [10**15] * 50000 else 2").survived);
}

TEST_CASE("an element taken out of a loaded list by arithmetic answers no member", "[native][list_arith]")
{
    check_renders({{"(loaded + [])[0]['b']", "1"}, {"([loaded[0]] + [])[0].b", "1"}, {"([loaded] * 2)[1][1].b", "2"}, {"loaded[1].b", "2"}});
    for(const char *read : {"(loaded + [])[0].b", "([] + loaded)[0].b", "(loaded * 1)[0].b", "(loaded[:1] + [])[0].b"})
    {
        INFO("expression: " << read);
        const ceiling::resolved out = resolve(read);
        CHECK_FALSE(out.survived);
        REQUIRE(out.messages.size() == 1);
        CHECK(out.messages.front().find("not an auxiliary document") != std::string::npos);
    }
}
