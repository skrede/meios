#include "list_probe.h"
#include "ceiling_probe.h"

#include <meios/xacro.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <cstddef>

namespace
{

using lists::check_errors;
using lists::check_renders;
using lists::check_exhausts;
using lists::check_unsupported;

meios::evaluator_limits at_most_length(std::size_t bytes)
{
    return meios::evaluator_limits{0, 0, 0, 0, 0, 0, 0, 0, 0, bytes};
}

meios::evaluator_limits at_most_steps(std::size_t count)
{
    return meios::evaluator_limits{0, 0, 0, 0, count};
}

}

TEST_CASE("lower maps the ASCII letters of a string", "[native][string]")
{
    check_renders({{"'aXa'.lower()", "axa"},
                   {"'AZ az[]@`09'.lower()", "az az[]@`09"},
                   {"''.lower()", ""},
                   {"'AICO1-4-V1'.lower().replace('-', '_')", "aico1_4_v1"},
                   {"'A B'.lower().split()[1]", "b"}});
    check_errors({{"'a'.lower(1)", "lower takes no argument"}, {"'a'.lower(x=1)", "lower takes no argument"}});
}

TEST_CASE("lower of a string holding a non-ASCII character refuses by name", "[native][string]")
{
    check_unsupported({{"'É'.lower()", "lower of a string holding a non-ASCII character"}, {"'ABC日'.lower()", "lower of a string holding a non-ASCII character"}});
}

TEST_CASE("replace puts one text in place of another from left to right without overlap", "[native][string]")
{
    check_renders({{"'a-b-c'.replace('-', '_')", "a_b_c"},
                   {"'aaa'.replace('aa', 'b')", "ba"},
                   {"'aaaa'.replace('aa', 'a')", "aa"},
                   {"'abc'.replace('abc', '')", ""},
                   {"'abc'.replace('x', 'y')", "abc"},
                   {"'a-b'.replace('-', '')", "ab"},
                   {"'a'.replace('a', 'aa')", "aa"},
                   {"'ab'.replace('abc', 'x')", "ab"},
                   {"''.replace('a', 'x')", ""},
                   {"'é'.replace('é', 'e')", "e"},
                   {"'e日e'.replace('e', 'é')", "é日é"}});
}

TEST_CASE("replace of an empty text inserts at every character boundary", "[native][string]")
{
    check_renders({{"'abc'.replace('', '.')", ".a.b.c."},
                   {"'abc'.replace('', '.', 2)", ".a.bc"},
                   {"'abc'.replace('', '.', 4)", ".a.b.c."},
                   {"'é日'.replace('', '.')", ".é.日."},
                   {"'é日'.replace('', '.', 2)", ".é.日"},
                   {"''.replace('', 'x')", "x"},
                   {"''.replace('', 'x', 1)", "x"},
                   {"''.replace('', 'x', 0)", ""},
                   {"''.replace('', '')", ""}});
}

TEST_CASE("the count of a replace bounds the matches it takes", "[native][string]")
{
    check_renders({{"'a-b-c'.replace('-', '_', 1)", "a_b-c"},
                   {"'a-b-c'.replace('-', '_', 0)", "a-b-c"},
                   {"'a-b-c'.replace('-', '_', -1)", "a_b_c"},
                   {"'a-b-c'.replace('-', '_', 9)", "a_b_c"},
                   {"'a-b-c'.replace('-', '_', True)", "a_b-c"},
                   {"'a-b-c'.replace('-', '_', False)", "a-b-c"},
                   {"'a-b-c'.replace('-', '_', count=1)", "a_b-c"}});
}

TEST_CASE("a replace call Python refuses is an error", "[native][string]")
{
    check_errors({{"'ab'.replace()", "both by position"},
                  {"'ab'.replace('a')", "both by position"},
                  {"'ab'.replace(old='a', new='b')", "both by position"},
                  {"'ab'.replace('a', new='b')", "both by position"},
                  {"'ab'.replace('a', 'b', foo=1)", "no parameter 'foo'"},
                  {"'ab'.replace('a', 'b', 1, 2)", "at most 3 arguments"},
                  {"'ab'.replace('a', 'b', 1, count=1)", "twice"},
                  {"'ab'.replace('a', 1)", "not an integer"},
                  {"'ab'.replace(None, 'a')", "not a null"},
                  {"'ab'.replace(['a'], 'a')", "not a sequence"},
                  {"'ab'.replace('a', 'b', None)", "the replace count must be an integer, not a null"},
                  {"'ab'.replace('a', 'b', 1.0)", "the replace count must be an integer, not a real"},
                  {"'ab'.replace('a', 'b', 10**30)", "a replace count past 64 bits"},
                  {"'ab'.replace('a', 'b', -(10**30))", "a replace count past 64 bits"}});
}

TEST_CASE("a replacement is held by the string-length ceiling before it is built", "[native][string][ceilings]")
{
    const std::string million = "('x' * 800000)";

    check_exhausts("s.replace('x', 'yy')", at_most_length(199), "string length");
    CHECK(lists::resolve("s.replace('x', 'yy')", meios::eval_policy::fail, at_most_length(200)).text == std::string(200, 'y'));
    CHECK(lists::resolve("s.replace('', 'y')", meios::eval_policy::fail, at_most_length(201)).survived);
    check_exhausts("s.replace('', 'y')", at_most_length(200), "string length");
    CHECK(lists::resolve(million + ".replace('x', '')").text.empty());
    check_exhausts(million + ".replace('x', " + million + ")", {}, "string length");
}

TEST_CASE("a search that could compare a long text at every place is held by the step ceiling", "[native][string][ceilings]")
{
    check_exhausts("('a' * 400000).replace('a' * 200000 + 'b', 'c')", {}, "evaluation step");
    check_exhausts("(s * 100).replace('xy', 'c')", at_most_steps(20), "evaluation step");
}

TEST_CASE("every other member of a string and the uncalled spellings keep refusing by name", "[native][string]")
{
    check_unsupported({{"'abc'.upper()", "answers no member 'upper'"},
                       {"'abc'.strip()", "answers no member 'strip'"},
                       {"'abc'.join(xs)", "answers no member 'join'"},
                       {"'abc'.title()", "answers no member 'title'"},
                       {"'abc'.lower", "answers no member 'lower'"},
                       {"'abc'.replace", "answers no member 'replace'"}});
}
