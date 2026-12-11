#include "ceiling_probe.h"

#include "meios/xacro/numeric_detail.h"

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

TEST_CASE("a precision rounds the exact binary value, an exact tie to even", "[native][format_real]")
{
    renders({ { "'%.3f' % 1.2345", "1.234" }, { "'%.2f' % 0.125", "0.12" }, { "'%.2f' % 2.675", "2.67" },
              { "'%.0f' % 0.5", "0" }, { "'%.0f' % 1.5", "2" }, { "'%05.1f' % -2.25", "-02.2" } });
}

TEST_CASE("an integer, a boolean or a wide integer formats as the real nearest it", "[native][format_real]")
{
    renders({ { "'%f' % 2", "2.000000" }, { "'%f' % True", "1.000000" }, { "'%f' % 2**63", "9223372036854775808.000000" },
              { "'%e' % 99999999999999999999", "1.000000e+20" }, { "'%F' % 1e20", "100000000000000000000.000000" } });
}

TEST_CASE("the scientific conversions spell an exponent of at least two digits", "[native][format_real]")
{
    renders({ { "'%e' % 12345.678", "1.234568e+04" }, { "'%E' % 0.0", "0.000000E+00" }, { "'%010.3e' % -1.5", "-1.500e+00" },
              { "'%e' % -0.0", "-0.000000e+00" }, { "'%.0e' % 2.5", "2e+00" } });
}

TEST_CASE("the general conversions choose a notation from the exponent after rounding", "[native][format_real]")
{
    renders({ { "'%g' % 0.0001", "0.0001" }, { "'%g' % 0.00001", "1e-05" }, { "'%g' % 123456789.0", "1.23457e+08" },
              { "'%g' % 999999.5", "1e+06" }, { "'%G' % 1e-10", "1E-10" }, { "'%.0g' % 123.0", "1e+02" },
              { "'%g' % 100000.0", "100000" }, { "'%g' % -0.0", "-0" }, { "'%.2g' % 9.96", "10" } });
}

TEST_CASE("the alternate form keeps the point and the trailing zeros", "[native][format_real]")
{
    renders({ { "'%#g' % 1.0", "1.00000" }, { "'%#.0f' % 3.0", "3." }, { "'%#.0e' % 1.0", "1.e+00" },
              { "'%#.0g' % 0.0", "0." }, { "'%#.3g' % 0.00001", "1.00e-05" }, { "'%#.0g' % 123.0", "1.e+02" } });
}

TEST_CASE("the sign and padding flags place the sign before any zeros", "[native][format_real]")
{
    renders({ { "'%+.1f' % 2.0", "+2.0" }, { "'% .1f' % 2.0", " 2.0" }, { "'%-8.2f|' % 1.5", "1.50    |" },
              { "'%0-5f|' % 1.5", "1.500000|" }, { "'%-+08.2f|' % 3.14159", "+3.14   |" }, { "'% +f' % 1", "+1.000000" },
              { "'%lf' % 1.5", "1.500000" }, { "'%.f' % 2.5", "2" } });
}

TEST_CASE("an infinity or a NaN takes the case of its conversion and pads like digits", "[native][format_real]")
{
    renders({ { "'%f' % 1e999", "inf" }, { "'%F' % (1e999 - 1e999)", "NAN" }, { "'%5.1f' % 1e999", "  inf" },
              { "'%05.1f' % -1e999", "-0inf" }, { "'%+F' % (1e999 - 1e999)", "+NAN" }, { "'%010F' % (1e999 - 1e999)", "0000000NAN" },
              { "'%#g' % 1e999", "inf" }, { "'%.2000000f' % 1e999", "inf" } });
}

TEST_CASE("a real past 2^53 and a subnormal spell their exact digits", "[native][format_real]")
{
    const ceiling::outcome large = once("'%f' % 1e300");
    CHECK(large.rendered.size() == 308);
    CHECK(large.rendered.starts_with("10000000000000000525047602552044202487044685811081591549158541"));
    CHECK(large.rendered.ends_with("459400540160.000000"));
    const ceiling::outcome tiny = once("'%.800e' % 5e-324");
    CHECK(tiny.rendered.size() == 807);
    CHECK(tiny.rendered.starts_with("4.940656458412465441765687928682213723650598026143247644255856825006755072702087518652998363616359923"));
    CHECK(tiny.rendered.ends_with("0000000e-324"));
    renders({ { "'%.50000g' % 0.1", "0.1000000000000000055511151231257827021181583404541015625" }, { "'%g' % 5e-324", "4.94066e-324" } });
}

TEST_CASE("literal text and an escaped percent sign pass through, and a sequence or mapping may go unconverted", "[native][format_real]")
{
    renders({ { "'%.1f%%' % 2.25", "2.2%" }, { "'%%%f' % 1", "%1.000000" }, { "'x = %.2f m' % 0.5", "x = 0.50 m" },
              { "'100%%' % dict(a=1)", "100%" }, { "'ab' % 'a b'.split()", "ab" } });
}

TEST_CASE("a malformed format, a mismatched operand count or a non-number operand refuses", "[native][format_real]")
{
    refuses(meios::eval_failure_kind::error,
            { { "'%f' % 'a'", "formats a number, not a string" }, { "'%f' % None", "not a null" }, { "'%f' % dict()", "not a mapping" },
              { "'%f' % 10**400", "too large for a real" }, { "'abc' % 5", "no conversion for its operand" }, { "'x' % 'y'", "no conversion" }, { "'%%' % 1", "no conversion" },
              { "'%' % 5", "ends inside a conversion" }, { "'%.' % 1", "ends inside a conversion" }, { "'%y' % 5", "'y' is not a format conversion" },
              { "'%5%' % 1", "'%' is not a format conversion" }, { "'%f %f' % 1.0", "more conversions" }, { "'%(a)f' % 1", "needs a mapping operand" },
              { "'%*f' % 5", "argument list" }, { "'%.99999999999999999999f' % 1.0", "past 2147483647" } });
}

TEST_CASE("a conversion the built-in evaluator does not format refuses as unsupported", "[native][format_real]")
{
    refuses(meios::eval_failure_kind::unsupported,
            { { "'%r' % 3", "'r' conversion" }, { "'%a' % 1.5", "'a' conversion" }, { "'%s' % dict(a=1)", "'s' conversion" },
              { "'%(a)f' % dict(a=1.0)", "naming a key" } });
}

TEST_CASE("a field is charged against the string-length ceiling before it is built", "[native][format_real]")
{
    CHECK(once("'%.2000000f' % 1.0").refused_on("string length"));
    CHECK(once("'%2000000f' % 1.0").refused_on("string length"));
    CHECK(once("'%.2000000e' % 1.0").refused_on("string length"));
    CHECK(once("'%#.2000000g' % 1.0").refused_on("string length"));
    CHECK(once("'%.2000000g' % 1.0").rendered == "1");
    CHECK(once("'%.2147483647g' % 0.0001").rendered == "0.000100000000000000004792173602385929598312941379845142364501953125");
    CHECK(once("'%8.2f' % 1.5", produced(8)).rendered == "    1.50");
    CHECK(once("'%8.2f' % 1.5", produced(7)).refused_on("string length"));
    CHECK(once("'%.6f' % 1.5", produced(7)).refused_on("string length"));
}

TEST_CASE("the precision primitives round correctly at any precision", "[native][format_real]")
{
    CHECK(meios::detail::print_fixed(2.675, 2) == "2.67");
    CHECK(meios::detail::print_fixed(0.125, 2) == "0.12");
    CHECK(meios::detail::print_scientific(1.2345, 2) == "1.23e+00");
    CHECK(meios::detail::print_fixed(1.7976931348623157e308, 6).size() == 316);
    const std::string subnormal = meios::detail::print_fixed(5e-324, 1074);
    CHECK(subnormal.size() == 1076);
    CHECK(subnormal.starts_with("0.000000"));
    CHECK(subnormal.ends_with("538682506419718265533447265625"));
}
