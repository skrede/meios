#include "string_probe.h"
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

meios::evaluator_limits elements(std::size_t count)
{
    return meios::evaluator_limits{ 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, count };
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
        CHECK(ran.failed);
        CHECK(ran.kind == kind);
        REQUIRE(ran.messages.size() == 1);
        CHECK(ran.messages.front().find(one.second) != std::string::npos);
    }
}

}

TEST_CASE("each conversion takes the next value of the list after a string's percent sign", "[native][format_arguments]")
{
    renders({ { "'%s-%d' % ('a', 3)", "a-3" }, { "'%s %s' % ('a', 'b')", "a b" }, { "'%s' % (1,)", "1" },
              { "'%s%s' % (1, 2,)", "12" }, { "'%s-%s' % ('a' if 1 else 'b', 2 * 3)", "a-6" } });
}

TEST_CASE("an empty list fills a format with no conversion", "[native][format_arguments]")
{
    renders({ { "'abc' % ()", "abc" }, { "'%%' % ()", "%" }, { "'%s %%' % ('a',)", "a %" } });
}

TEST_CASE("a parenthesized operand without a comma is a grouping", "[native][format_arguments]")
{
    renders({ { "'%s' % (1) + 'x'", "1x" }, { "'%s%s' % ((1), 2)", "12" }, { "'%d' % (2 * 3)", "6" } });
}

TEST_CASE("a list with too few or too many values refuses", "[native][format_arguments]")
{
    refuses(meios::eval_failure_kind::error,
            { { "'%s %s' % ('a',)", "more conversions than its argument list of 1 value" },
              { "'%s' % ('a', 'b')", "fewer values than its argument list of 2 values" },
              { "'x' % (1, 2)", "fewer values" }, { "'%s' % ()", "than its empty argument list" } });
}

TEST_CASE("a star width or precision takes the next integer of the list", "[native][format_arguments]")
{
    renders({ { "'%*d|' % (4, 3)", "   3|" }, { "'%-*d|' % (4, 3)", "3   |" }, { "'%.*f' % (2, 1.005)", "1.00" },
              { "'%-*.*f|%s' % (8, 2, 1.5, 'k')", "1.50    |k" }, { "'%*d' % (True, 1)", "1" } });
}

TEST_CASE("a negative star width left-justifies and a negative star precision reads as zero", "[native][format_arguments]")
{
    renders({ { "'%*d|' % (-4, 3)", "3   |" }, { "'%.*f' % (-2, 1.005)", "1" }, { "'%*s|' % (-3, 'é')", "é  |" } });
}

TEST_CASE("a star with no integer to take refuses", "[native][format_arguments]")
{
    refuses(meios::eval_failure_kind::error,
            { { "'%*d' % 3", "more conversions than its one operand fills" }, { "'%*d' % ('a', 3)", "takes an integer, not a string" },
              { "'%*d' % (2.5, 1)", "not a real" }, { "'%*d' % (10**30, 1)", "past 2147483647" },
              { "'%.*f' % (-2**40, 1.0)", "past 2147483647" } });
}

TEST_CASE("a star width is charged against the string-length ceiling before its field is built", "[native][format_arguments]")
{
    CHECK(once("'%*d' % (10**9, 1)").refused_on("string length"));
    CHECK(once("'%.*f' % (10**9, 1.0)").refused_on("string length"));
    CHECK(once("'%-*s|' % (2000000, 'a')").refused_on("string length"));
}

TEST_CASE("each value of the list is charged as an element", "[native][format_arguments]")
{
    CHECK(once("'%s%s' % (1, 2)", elements(2)).rendered == "12");
    CHECK(once("'%s%s%s' % (1, 2, 3)", elements(2)).refused_on("collection element"));
}

TEST_CASE("a mapping operand fills the conversions naming its keys", "[native][format_arguments]")
{
    renders({ { "'%(a)s/%(b)d' % dict(a='x', b=2)", "x/2" }, { "'abc' % dict(a=1)", "abc" },
              { "'%(a)s %(a)s' % dict(a=1)", "1 1" }, { "'%(a)05.1f|' % dict(a=2.25)", "002.2|" } });
}

TEST_CASE("a missing key, a key without a mapping or a key beside a positional conversion refuses", "[native][format_arguments]")
{
    refuses(meios::eval_failure_kind::error,
            { { "'%(z)s' % dict(a=1)", "no key 'z'" }, { "'%(a(b))s' % dict(a=1)", "no key 'a(b)'" },
              { "'%(a)s %s' % dict(a=1)", "takes that key's value alone" }, { "'%(a)*d' % dict(a=1)", "takes that key's value alone" },
              { "'%(a)s' % ('x',)", "needs a mapping operand" }, { "'%(a)s' % 'x'", "needs a mapping operand" },
              { "'%(a' % dict(a=1)", "ends inside a conversion" } });
}

TEST_CASE("a mapping loaded from a document formats as an authored one", "[native][format_arguments]")
{
    const strings::outcome loaded = strings::evaluate("'%(path)s|%(xyz)s' % config");
    CHECK_FALSE(loaded.failed);
    CHECK(loaded.rendered == "meshes/base.dae|0.1 0.2 0.3");
    CHECK(strings::evaluate("'%(path)s|%(xyz)s' % table").failed);
}

TEST_CASE("r and a write a number, a boolean or None as s writes it", "[native][format_arguments]")
{
    renders({ { "'%r' % 1.5", "1.5" }, { "'%a' % 2", "2" }, { "'%r' % None", "None" }, { "'%r' % True", "True" },
              { "'%5r|' % 1.5", "  1.5|" }, { "'%.2r' % 1.5", "1." }, { "'%r' % 10**30", "1000000000000000000000000000000" } });
}

TEST_CASE("r or a of a string and a tuple outside the operand of percent are left to eval-python", "[native][format_arguments]")
{
    refuses(meios::eval_failure_kind::unsupported,
            { { "'%r' % 'x'", "use eval-python" }, { "'%a' % 'x'", "use eval-python" }, { "(1, 2)", "use eval-python" },
              { "'a' + ('b', 'c')", "use eval-python" }, { "1 % (1, 2)", "use eval-python" },
              { "'%s' % ('a', 'b')[0]", "use eval-python" }, { "'%s' % (1, 2).x", "use eval-python" } });
}
