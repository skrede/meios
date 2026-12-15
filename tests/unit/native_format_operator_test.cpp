#include "ceiling_probe.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <cstddef>
#include <utility>
#include <string_view>
#include <initializer_list>

namespace
{

using spelling = std::pair<std::string_view, std::string_view>;

ceiling::outcome once(std::string_view expression, const meios::evaluator_limits &ceilings = {})
{
    meios::detail::eval_session session(ceilings);
    return ceiling::evaluate(expression, session);
}

meios::evaluator_limits produced(std::size_t length)
{
    return meios::evaluator_limits{ 0, 0, 0, 0, 0, 0, 0, 0, 0, length };
}

void renders(std::initializer_list<spelling> cases)
{
    for(const spelling &one : cases)
    {
        INFO("expression: " << one.first);
        const ceiling::outcome ran = once(one.first);
        CHECK_FALSE(ran.failed);
        CHECK(ran.rendered == one.second);
    }
}

void refuses(meios::eval_failure_kind kind, std::initializer_list<spelling> cases)
{
    for(const spelling &one : cases)
    {
        INFO("expression: " << one.first);
        const ceiling::outcome ran = once(one.first);
        CHECK(ran.kind == kind);
        REQUIRE(ran.messages.size() == 1);
        CHECK(ran.messages.front().find(one.second) != std::string::npos);
    }
}

}

TEST_CASE("a real under d i u writes its integer part and a boolean reads as 0 or 1", "[native][format_operator]")
{
    renders({ { "'%d' % 3.7", "3" }, { "'%d' % -3.7", "-3" }, { "'%i' % True", "1" }, { "'%u' % 7", "7" },
              { "'%d' % -0.5", "0" }, { "'%d' % 1e20", "100000000000000000000" }, { "'%i' % 2.5e16", "25000000000000000" } });
}

TEST_CASE("the sign flags and the zero flag place the sign before any zeros", "[native][format_operator]")
{
    renders({ { "'%+d' % 5", "+5" }, { "'%05d' % -42", "-0042" }, { "'% d' % 5", " 5" }, { "'%-6d|' % 5", "5     |" },
              { "'%0-6d|' % -5", "-5    |" }, { "'%+ d' % 5", "+5" } });
}

TEST_CASE("a precision is the least count of digits and holds alongside the zero flag", "[native][format_operator]")
{
    renders({ { "'%.3d' % -5", "-005" }, { "'%5.2d' % 3", "   03" }, { "'%05.2d' % 3", "00003" }, { "'%.0d' % 0", "0" },
              { "'%#.5x' % 255", "0x000ff" } });
}

TEST_CASE("the alternate form prefixes a hexadecimal or octal integer after its sign", "[native][format_operator]")
{
    renders({ { "'%x' % 255", "ff" }, { "'%#X' % 255", "0XFF" }, { "'%#o' % 8", "0o10" }, { "'%#x' % -255", "-0xff" },
              { "'%#010x' % 255", "0x000000ff" }, { "'%#010x' % -255", "-0x00000ff" }, { "'%#x' % 0", "0x0" },
              { "'%#o' % 0", "0o0" }, { "'%x' % True", "1" }, { "'%#d' % 5", "5" } });
}

TEST_CASE("a 64-bit integer at either end writes every digit", "[native][format_operator]")
{
    renders({ { "'%d' % -2**63", "-9223372036854775808" }, { "'%x' % -2**63", "-8000000000000000" },
              { "'%o' % (2**63 - 1)", "777777777777777777777" }, { "'%d' % 2**63", "9223372036854775808" } });
}

TEST_CASE("a wide integer writes exactly in every base", "[native][format_operator]")
{
    renders({ { "'%d' % 10**30", "1000000000000000000000000000000" }, { "'%x' % 2**64", "10000000000000000" },
              { "'%X' % (2**64 - 1)", "FFFFFFFFFFFFFFFF" }, { "'%o' % 2**70", "200000000000000000000000" },
              { "'%#o' % -2**70", "-0o200000000000000000000000" }, { "'%x' % -2**64", "-10000000000000000" },
              { "'%x' % (2**200 + 2**33 + 5)", "100000000000000000000000000000000000000000200000005" },
              { "'%X' % 3**100", "5A4653CA673768565B41F775D6947D55CF3813D1" } });
}

TEST_CASE("a real past 2^63 under d writes every digit of its exact value", "[native][format_operator]")
{
    const ceiling::outcome large = once("'%d' % -1e300");
    CHECK(large.rendered.size() == 302);
    CHECK(large.rendered.starts_with("-10000000000000000525047602552044202487044685811081591549158541"));
    CHECK(large.rendered.ends_with("459400540160"));
}

TEST_CASE("s writes the text a substitution writes, its width and precision counting code points", "[native][format_operator]")
{
    renders({ { "'%s' % 1.5", "1.5" }, { "'%s' % True", "True" }, { "'%s' % None", "None" }, { "'%s' % 2**64", "18446744073709551616" },
              { "'%s' % 1e16", "1e+16" }, { "'%5s|' % 'ab'", "   ab|" }, { "'%-5s|' % 'ab'", "ab   |" }, { "'%.1s' % 'éa'", "é" },
              { "'%3s|' % 'éé'", " éé|" }, { "'%05s' % 'a'", "    a" }, { "'%+s' % 'a'", "a" }, { "'%.0s|' % 'ab'", "|" } });
}

TEST_CASE("c writes one character from a code point or a one-character string", "[native][format_operator]")
{
    renders({ { "'%c' % 65", "A" }, { "'%c' % 'é'", "é" }, { "'%c' % 8364", "€" }, { "'%c' % 128512", "\xF0\x9F\x98\x80" },
              { "'%5c|' % 65", "    A|" }, { "'%-3c|' % 'é'", "é  |" }, { "'%.0c|' % 65", "A|" }, { "'%c' % True", "\x01" } });
}

TEST_CASE("an operand of the wrong kind or a code point outside Unicode refuses", "[native][format_operator]")
{
    refuses(meios::eval_failure_kind::error,
            { { "'%d' % 'a'", "formats a number, not a string" }, { "'%x' % 1.5", "formats an integer, not a real" },
              { "'%o' % None", "formats an integer, not a null" }, { "'%c' % 'ab'", "one character, not of 2" },
              { "'%c' % ''", "one character, not of 0" }, { "'%c' % 3.0", "one-character string, not a real" },
              { "'%c' % 1114112", "from 0 to 1114111" }, { "'%c' % -1", "from 0 to 1114111" },
              { "'%c' % 2**70", "from 0 to 1114111" }, { "'%c' % 55296", "surrogate" },
              { "'%d' % 1e999", "not an infinity" }, { "'%d' % (1e999 - 1e999)", "not a NaN" },
              { "'%d %d' % 5", "more conversions" }, { "'%d' % 'a b'.split()", "not a sequence" } });
}

TEST_CASE("a sequence or mapping under s writes its text, and a string under r or a is left to eval-python", "[native][format_operator]")
{
    renders({ { "'%s' % dict(a=1)", "{'a': 1}" }, { "'%s' % 'a b'.split()", "['a', 'b']" } });
    refuses(meios::eval_failure_kind::unsupported,
            { { "'%s' % ['é']", "'s' conversion of a sequence holding a string with a non-ASCII character" },
              { "'%r' % 'x'", "'r' conversion of a string" }, { "'%a' % 'x'", "'a' conversion of a string" } });
}

TEST_CASE("an integer, string or character field is charged before it is built", "[native][format_operator]")
{
    CHECK(once("'%2000000d' % 1").refused_on("string length"));
    CHECK(once("'%.2000000d' % 1").refused_on("string length"));
    CHECK(once("'%#.2000000x' % 2**70").refused_on("string length"));
    CHECK(once("'%2000000s' % 'a'").refused_on("string length"));
    CHECK(once("'%2000000c' % 65").refused_on("string length"));
    CHECK(once("'%8d' % 5", produced(8)).rendered == "       5");
    CHECK(once("'%8d' % 5", produced(7)).refused_on("string length"));
    CHECK(once("'%#.4x' % 5", produced(5)).refused_on("string length"));
    CHECK(once("'%3s' % 'é'", produced(4)).rendered == "  é");
    CHECK(once("'%3s' % 'é'", produced(3)).refused_on("string length"));
}
