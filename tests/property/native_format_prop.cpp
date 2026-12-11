#include <meios/xacro.h>

#include <rapidcheck.h>
#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cmath>
#include <cstdio>
#include <string>
#include <cstdint>
#include <cstdlib>
#include <charconv>

namespace
{

std::string formatted(const std::string &expression)
{
    meios::core_evaluator evaluator;
    const meios::eval_scope scope;
    meios::log_sink sink;
    const meios::value result = evaluator.eval(expression, scope, sink);
    RC_ASSERT_FALSE(evaluator.failed());
    RC_ASSERT(result.kind() == meios::value_kind::string);
    return *result.text();
}

// Seventeen significant digits name every double, so the literal reads back as the generated value.
std::string literal_of(double number)
{
    std::array<char, 40> buffer{};
    std::snprintf(buffer.data(), buffer.size(), "%.17g", number);
    return std::string(buffer.data());
}

std::string hexadecimal(std::int64_t number)
{
    std::array<char, 24> buffer{};
    const std::to_chars_result made = std::to_chars(buffer.data(), buffer.data() + buffer.size(), number, 16);
    return std::string(buffer.data(), made.ptr);
}

void check_real_round_trip()
{
    const double number = *rc::gen::arbitrary<double>();
    RC_PRE(std::isfinite(number));
    const std::string text = formatted("'%.17g' % (" + literal_of(number) + ")");
    RC_ASSERT(std::strtod(text.c_str(), nullptr) == number);
}

void check_integer_spellings()
{
    const std::int64_t number = *rc::gen::arbitrary<std::int64_t>();
    const std::string literal = "(" + std::to_string(number) + ")";
    RC_ASSERT(formatted("'%d' % " + literal) == std::to_string(number));
    RC_ASSERT(formatted("'%x' % " + literal) == hexadecimal(number));
}

}

TEST_CASE("a formatted number reads back to the value it formats", "[native][property][format]")
{
    REQUIRE(rc::check("a real at seventeen significant digits reads back to itself", check_real_round_trip));
    REQUIRE(rc::check("an integer under d and x spells as the standard library spells it", check_integer_spellings));
}
