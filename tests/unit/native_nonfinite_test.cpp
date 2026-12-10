#include "arith_probe.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <utility>
#include <string_view>
#include <initializer_list>

namespace
{

using rendering = std::pair<std::string_view, std::string_view>;

void require_renders(std::initializer_list<rendering> rows)
{
    for(const auto &[expression, rendered] : rows)
    {
        INFO("expression: " << expression);
        const arith::outcome ran = arith::evaluate(expression);
        REQUIRE_FALSE(ran.failed);
        CHECK(ran.rendered == rendered);
    }
}

void require_refuses(std::initializer_list<std::string_view> expressions)
{
    for(const std::string_view expression : expressions)
    {
        INFO("expression: " << expression);
        CHECK(arith::evaluate(expression).failed);
    }
}

}

TEST_CASE("a real literal past the double range reads as an infinity", "[native][nonfinite]")
{
    require_renders({{"1e999", "inf"}, {"-1e999", "-inf"}, {"1e309", "inf"}});
}

TEST_CASE("real arithmetic overflows to an infinity and leaves an undefined result as a NaN", "[native][nonfinite]")
{
    require_renders({{"1e308 * 10", "inf"}, {"1e308 / 1e-10", "inf"}, {"1e999 - 1e999", "nan"}, {"-(1e999 - 1e999)", "nan"}, {"True * 1e999", "inf"}});
}

TEST_CASE("division and remainder by an infinity keep the floored rule", "[native][nonfinite]")
{
    require_renders({{"1 / 1e999", "0.0"}, {"1 % 1e999", "1.0"}, {"-1 % 1e999", "inf"}, {"1 % -1e999", "-inf"}, {"-1.0 // 1e999", "-1.0"}, {"1e999 // 1", "nan"}, {"1e999 % 1", "nan"}});
}

TEST_CASE("a power with an infinite operand renders its limit", "[native][nonfinite]")
{
    require_renders({{"1e999 ** 2", "inf"}, {"1e999 ** 0", "1.0"}, {"2 ** 1e999", "inf"}, {"0.5 ** 1e999", "0.0"}, {"(-1e999) ** 3", "-inf"}});
}

TEST_CASE("a power of finite operands that leaves the reals still refuses", "[native][nonfinite]")
{
    require_refuses({"10.0 ** 400", "0.0 ** -1", "(-8.0) ** 0.5"});
}

TEST_CASE("a zero divisor refuses whatever the dividend", "[native][nonfinite]")
{
    require_refuses({"1 / 0", "1e999 / 0", "1e999 // 0.0", "(1e999 - 1e999) % 0"});
}

TEST_CASE("an infinity orders past every integer and equals itself", "[native][nonfinite]")
{
    require_renders({{"10**400 < 1e999", "True"}, {"-10**400 > -1e999", "True"}, {"10**400 == 1e999", "False"}, {"1e999 == 1e999", "True"}, {"9223372036854775807 < 1e999", "True"}});
}

TEST_CASE("a NaN is unordered against every number, itself included", "[native][nonfinite]")
{
    require_renders({{"(1e999 - 1e999) != (1e999 - 1e999)", "True"},
                     {"(1e999 - 1e999) == (1e999 - 1e999)", "False"},
                     {"(1e999 - 1e999) < 1", "False"},
                     {"1 <= (1e999 - 1e999)", "False"},
                     {"10**400 > (1e999 - 1e999)", "False"},
                     {"(1e999 - 1e999) >= 10**400", "False"}});
}

TEST_CASE("a mathematics function still refuses a non-finite argument or result", "[native][nonfinite]")
{
    require_refuses({"sin(1e999)", "sqrt(1e999)", "floor(1e999)", "ceil(1e999 - 1e999)", "abs(-1e999)", "max(1e999, 1)"});
}

TEST_CASE("an infinity or a NaN is true", "[native][nonfinite]")
{
    require_renders({{"not 1e999", "False"}, {"(1e999 - 1e999) and 1", "1"}, {"1 if -1e999 else 2", "1"}});
}
