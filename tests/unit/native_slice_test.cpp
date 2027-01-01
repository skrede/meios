#include "list_probe.h"

#include <meios/xacro.h>

#include <catch2/catch_test_macros.hpp>

#include <string_view>

using lists::resolve;
using lists::check_errors;
using lists::check_renders;
using lists::check_exhausts;
using lists::check_unsupported;

TEST_CASE("a slice takes the elements from its start up to its stop", "[native][slice]")
{
    check_renders({{"xs[:2]", "[1, 2]"}, {"xs[-2:]", "[3, 4]"}, {"xs[1:]", "[2, 3, 4]"}, {"xs[:-1]", "[1, 2, 3]"}, {"xs[1:3]", "[2, 3]"}, {"xs[:]", "[1, 2, 3, 4]"},
                   {"xs[::]", "[1, 2, 3, 4]"}, {"xs[ 1 : 2 ]", "[2]"}});
}

TEST_CASE("a slice's step skips elements and a negative one reverses them", "[native][slice]")
{
    check_renders({{"xs[::-1]", "[4, 3, 2, 1]"}, {"xs[::2]", "[1, 3]"}, {"xs[3:0:-2]", "[4, 2]"}, {"xs[::True]", "[1, 2, 3, 4]"}, {"xs[1::-1]", "[2, 1]"}});
}

TEST_CASE("a slice bound past the list is moved onto it", "[native][slice]")
{
    check_renders({{"xs[5:]", "[]"}, {"xs[3:1]", "[]"}, {"[][:]", "[]"}, {"[][::-1]", "[]"}, {"xs[-99:99]", "[1, 2, 3, 4]"}, {"xs[99::-1]", "[4, 3, 2, 1]"},
                   {"xs[:-99:-1]", "[4, 3, 2, 1]"}});
}

TEST_CASE("a slice bound or step at the edge of 64 bits or past it overflows nothing", "[native][slice]")
{
    check_renders({{"xs[:10**30]", "[1, 2, 3, 4]"}, {"xs[10**30:]", "[]"}, {"xs[-(10**30):]", "[1, 2, 3, 4]"}, {"xs[::10**30]", "[1]"}, {"xs[::-(10**30)]", "[4]"},
                   {"xs[::-9223372036854775808]", "[4]"}, {"xs[-9223372036854775808:9223372036854775807]", "[1, 2, 3, 4]"}, {"xs[1::9223372036854775807]", "[2]"}});
}

TEST_CASE("a boolean bounds a slice as a number and None as nothing", "[native][slice]")
{
    check_renders({{"xs[True:]", "[2, 3, 4]"}, {"xs[None:2]", "[1, 2]"}, {"xs[None:None:None]", "[1, 2, 3, 4]"}});
}

TEST_CASE("a slice bound is an expression of its own, ending at the colon", "[native][slice]")
{
    check_renders({{"xs[(1 if True else 2):]", "[2, 3, 4]"}, {"xs[1 if False else 2:3]", "[3]"}, {"xs[1:3 if False else 2:1]", "[2]"}, {"xs[1 or 2:3]", "[2, 3]"},
                   {"xs[False and 1:3]", "[1, 2, 3]"}, {"xs[xs[0]:xs[2]]", "[2, 3]"}, {"xs[xs[:2][0]:]", "[2, 3, 4]"}, {"xs[1 == 1 : 2 in [2] : 1]", "[]"}, {"xs[1 & 1:]", "[2, 3, 4]"}, {"xs[:1 & 1]", "[1]"}});
}

TEST_CASE("a slice is a list to what follows it", "[native][slice]")
{
    check_renders({{"xs[:2][0]", "1"}, {"xs[:3][1:][0]", "2"}, {"2 in xs[:2]", "True"}, {"xs[:2] == [1, 2]", "True"}, {"3 if xs[4:] else 5", "5"},
                   {"'%s %s' % (xs[:2], xs[1:][0])", "[1, 2] 2"}, {"dict(a=xs[:1])", "{'a': [1]}"}, {"'a b c'.split()[1:]", "['b', 'c']"}, {"[[1, 2], [3]][0][1:]", "[2]"}});
}

TEST_CASE("a zero step and a bound of another kind refuse under every policy", "[native][slice]")
{
    check_errors({{"xs[::0]", "step of a slice is zero"}, {"xs[::False]", "step of a slice is zero"}, {"xs[1.0:]", "not a real"}, {"xs[:'a']", "not a string"},
                  {"xs[[1]:]", "not a sequence"}, {"'abcd'[1.0:]", "not a real"}, {"'abcd'[::0]", "step of a slice is zero"}});
}

TEST_CASE("a slice of a value with no elements refuses, naming its kind", "[native][slice]")
{
    check_errors({{"dict(a=1)[:1]", "a mapping cannot be sliced"}, {"None[:1]", "a null cannot be sliced"}, {"5[:1]", "an integer cannot be sliced"}});
}

TEST_CASE("a slice of a string refuses by name and is left as written", "[native][slice]")
{
    check_unsupported({{"'abcd'[1:3]", "a slice of a string"}, {"''[:]", "a slice of a string"}});
}

TEST_CASE("a malformed slice refuses", "[native][slice]")
{
    check_errors({{"xs[1:2,]", "expected ']'"}, {"xs[:, 1]", "expected ']'"}, {"xs[1:,2]", "expected ']'"}, {"xs[1:", "where an operand is expected"}, {"xs[1:2", "expected ']'"},
                  {"xs[:::]", "unexpected ':'"}, {"xs[1:2:3:4]", "unexpected ':'"}, {"xs[1:2 3]", "unexpected '3'"}, {"xs[:and]", "unexpected 'and'"}, {"xs[: + ]", "unexpected ']'"}});
}

TEST_CASE("a construct that held a colon keeps its refusal", "[native][slice]")
{
    check_unsupported({{":", "expression at ':'"}, {"1 +: 2", "expression at ':'"}, {"xs[1 + : 2]", "expression at ':'"}, {"[:]", "expression at ':'"}, {"max(:)", "expression at ':'"},
                       {"lambda x: x", "a lambda"}, {"xs[lambda: 1]", "a lambda"}, {"{'a': 1}", "expression at '{'"}, {"xs[1 @ 1]", "subscript form at '@'"},
                       {"xs[:1 @ 1]", "subscript form at '@'"}});
    check_errors({{"max(1:2)", "unexpected ':'"}, {"1: 2", "unexpected ':'"}, {"[1:2]", "unexpected ':'"}, {"[1:", "unexpected ':'"}, {"xs[(1:2)]", "unexpected ':'"}, {": 08", "leading zero"}});
}

TEST_CASE("a colon in a branch not taken is judged as in one that is", "[native][slice]")
{
    check_renders({{"3 if True else xs[1:2]", "3"}, {"3 if True else xs[1:2, ::3, :]", "3"}, {"3 if True else xs[1:, 2]", "3"}, {"xs[1:2] if False else 3", "3"}});
    check_errors({{"3 if True else xs[:::]", "unexpected ':'"}, {"3 if True else (1:2)", "unexpected ':'"}, {"True or 1:2", "unexpected ':'"}});
}

TEST_CASE("a slice is charged its elements and the text they hold before it is built", "[native][slice]")
{
    check_exhausts("xs[:3]", lists::at_most_elements(2), "collection element");
    check_exhausts("[s, s][:]", lists::at_most_bytes(399), "byte");
    CHECK(resolve("xs[:2][0]", meios::eval_policy::fail, lists::at_most_elements(2)).survived);
}

TEST_CASE("a slice of a loaded list keeps the origin of the list and of its elements", "[native][slice]")
{
    check_renders({{"loaded[:1][0].b", "1"}, {"loaded[::-1][0].b", "2"}, {"[loaded][:1][0][1].b", "2"}});
}
