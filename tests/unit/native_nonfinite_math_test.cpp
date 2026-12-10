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

TEST_CASE("a mathematics function renders an infinity computed from an infinite input", "[native][nonfinite]")
{
    require_renders({{"sqrt(1e999)", "inf"}, {"abs(-1e999)", "inf"}, {"atan(1e999)", "1.5707963267948966"}, {"atan(-1e999)", "-1.5707963267948966"}});
}

TEST_CASE("degrees and radians are plain products that overflow to an infinity", "[native][nonfinite]")
{
    require_renders({{"degrees(1e308)", "inf"}, {"radians(1e999)", "inf"}, {"degrees(1e999 - 1e999)", "nan"}});
}

TEST_CASE("a NaN input passes through a mathematics function", "[native][nonfinite]")
{
    require_renders({{"sin(1e999 - 1e999)", "nan"}, {"sqrt(1e999 - 1e999)", "nan"}, {"atan2(1e999 - 1e999, 1)", "nan"}});
}

TEST_CASE("atan2 maps infinite inputs to their angles", "[native][nonfinite]")
{
    require_renders({{"atan2(1e999, 1)", "1.5707963267948966"}, {"atan2(1e999, -1e999)", "2.356194490192345"}});
}

TEST_CASE("a function refuses a NaN it computes from an input that is not one", "[native][nonfinite]")
{
    require_refuses({"sin(1e999)", "cos(-1e999)", "tan(1e999)", "sqrt(-1)", "sqrt(-1e999)", "acos(2)", "asin(1e999)"});
}

TEST_CASE("floor and ceil refuse an input that is not finite", "[native][nonfinite]")
{
    require_refuses({"floor(1e999)", "floor(-1e999)", "ceil(1e999)", "ceil(1e999 - 1e999)"});
}

TEST_CASE("max and min keep the first operand of an unordered comparison", "[native][nonfinite]")
{
    require_renders({{"max(1e999 - 1e999, 1)", "nan"},
                     {"max(1, 1e999 - 1e999)", "1"},
                     {"max(1, 1e999 - 1e999, 2)", "2"},
                     {"min(1e999 - 1e999, 1)", "nan"},
                     {"min(1, 1e999 - 1e999)", "1"}});
}

TEST_CASE("max and min order an infinity past every finite operand", "[native][nonfinite]")
{
    require_renders({{"min(1e999, 1)", "1"}, {"max(1e999, 1)", "inf"}, {"min(-1e999, 1)", "-inf"}});
}
