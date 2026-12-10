#include "string_probe.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <utility>
#include <string_view>

namespace
{

void check_fields(std::string_view expression, std::string_view fields)
{
    INFO("expression: " << expression);
    const meios::value result = strings::evaluated(std::string(expression));
    REQUIRE(result.kind() == meios::value_kind::sequence);
    CHECK(strings::joined(result) == fields);
}

}

TEST_CASE("split with no separator splits on runs of whitespace and keeps no empty field", "[native][string][split]")
{
    check_fields("'  a  b '.split()", "a|b");
    check_fields("'a b\tc'.split()", "a|b|c");
    check_fields("'a\x0b\x0c\x1c b'.split()", "a|b");
    check_fields("'ab'.split()", "ab");
    CHECK(strings::evaluated("''.split()").size() == 0);
    CHECK(strings::evaluated("' \t '.split()").size() == 0);
}

TEST_CASE("the whitespace split reads every space Python's isspace() holds, beyond ASCII", "[native][string][split]")
{
    check_fields("'a\u00a0b\u3000c\u2028d'.split()", "a|b|c|d");
    check_fields("'a\u0085b\u1680c'.split()", "a|b|c");
    check_fields("'a\u200bb'.split()", "a\u200bb");
    check_fields("'\u00e9 \u00fc'.split()", "\u00e9|\u00fc");
}

TEST_CASE("None as the separator is the whitespace split, by position or by keyword", "[native][string][split]")
{
    check_fields("'a  b'.split(None)", "a|b");
    check_fields("'a  b'.split(sep=None)", "a|b");
    check_fields("' a  b c'.split(None, 1)", "a|b c");
    check_fields("' a  b c '.split(None, 1)", "a|b c ");
    check_fields("'  a b '.split(None, 0)", "a b ");
    CHECK(strings::evaluated("'   '.split(None, 0)").size() == 0);
}

TEST_CASE("a count bounds the splits made, the rest kept as the last field", "[native][string][split]")
{
    check_fields("'a b c'.split(' ', 1)", "a|b c");
    check_fields("'a,b,c'.split(',', 1)", "a|b,c");
    check_fields("'a b'.split(' ', 0)", "a b");
    check_fields("'a,,b'.split(',', 1)", "a|,b");
    check_fields("'a b'.split(' ', 9)", "a|b");
    check_fields("'a b c'.split(' ', True)", "a|b c");
    check_fields("'a b c'.split(' ', False)", "a b c");
    CHECK(strings::evaluate("'a,b,c'.split(',', 1)[1]").rendered == "b,c");
}

TEST_CASE("a negative count is no limit", "[native][string][split]")
{
    check_fields("'a b c'.split(' ', -1)", "a|b|c");
    check_fields("'a b c'.split(maxsplit=-5)", "a|b|c");
    check_fields("'a b c'.split(' ', -9223372036854775807)", "a|b|c");
}

TEST_CASE("sep= and maxsplit= bind as keywords, in either order", "[native][string][split]")
{
    check_fields("'a b c'.split(sep=' ', maxsplit=1)", "a|b c");
    check_fields("'a b c'.split(maxsplit=1, sep=' ')", "a|b c");
    check_fields("'a b c'.split(maxsplit=1)", "a|b c");
    check_fields("'a,b c'.split(',', maxsplit=1)", "a|b c");
}

TEST_CASE("a count that is not an integer, and an argument split does not take, refuse", "[native][string][split]")
{
    const std::pair<std::string_view, std::string_view> refused[] = {
        { "'a'.split(' ', 1.5)", "the split count must be an integer, not a real" },
        { "'a'.split(' ', 'x')", "the split count must be an integer, not a string" },
        { "'a'.split(' ', None)", "the split count must be an integer" },
        { "'a'.split(' ', 99999999999999999999)", "past 64 bits" },
        { "'a'.split(nope=1)", "split has no parameter 'nope'" },
        { "'a'.split(' ', 1, 2)", "split takes at most 2 arguments" },
        { "'a'.split(' ', sep=' ')", "split receives 'sep' twice" },
        { "'a'.split(table)", "the separator must be text or None, not a mapping" }
    };

    for(const std::pair<std::string_view, std::string_view> &one : refused)
    {
        INFO("expression: " << one.first);
        const strings::outcome ran = strings::evaluate(std::string(one.first));
        CHECK(ran.failed);
        CHECK(ran.kind == meios::eval_failure_kind::error);
        REQUIRE_FALSE(ran.messages.empty());
        CHECK(ran.messages.front().find(one.second) != std::string::npos);
    }
}
