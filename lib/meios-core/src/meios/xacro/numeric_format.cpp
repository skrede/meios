#include "numeric_detail.h"

#include "meios/xacro/detail/numeric.h"

#include <array>
#include <cmath>
#include <string>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <charconv>
#include <system_error>

namespace meios::detail
{

// A value is d.ddd x 10^E, so the fixed spelling carrying the same significand has
// (significant - 1) - E digits after the point, and none at all once E overtakes them.
std::int32_t fixed_fraction(std::int32_t significant, std::int32_t exponent)
{
    const std::int32_t fraction = significant - 1 - exponent;
    return fraction < 0 ? 0 : fraction;
}

// Python's float repr picks notation from the decimal exponent alone, not by shorter spelling: 1e-4 and 1e15 print
// fixed, 1e-5 and 1e16 scientific, and xacro emits "-0.0005" where shorter-wins would emit "-5e-04".
notation choose_notation(std::int32_t exponent)
{
    constexpr std::int32_t smallest_fixed = -4;
    constexpr std::int32_t largest_fixed = 15;
    if(exponent < smallest_fixed || exponent > largest_fixed)
        return notation::scientific;
    return notation::fixed;
}

#if MEIOS_HAS_FLOAT_CHARCONV

namespace
{

std::int32_t significant_digits(const std::string &scientific, std::size_t e_pos)
{
    std::int32_t digits = 0;
    for(std::size_t at = 0; at < e_pos; ++at)
        digits += (scientific[at] >= '0' && scientific[at] <= '9') ? 1 : 0;
    return digits;
}

}

// to_chars' general form applies its own shorter-wins rule, so the significand is taken in scientific form and
// respelled fixed where the notation asks for it.
std::string print_finite_shortest(double number)
{
    std::array<char, 64> buffer{};
    char *last = buffer.data() + buffer.size();
    std::to_chars_result made =
        std::to_chars(buffer.data(), last, number, std::chars_format::scientific);
    const std::string scientific(buffer.data(), made.ptr);

    const std::size_t e_pos = scientific.find('e');
    const std::int32_t exponent = std::atoi(scientific.c_str() + e_pos + 1);
    if(choose_notation(exponent) == notation::scientific)
        return scientific;

    const std::int32_t fraction = fixed_fraction(significant_digits(scientific, e_pos), exponent);
    made = std::to_chars(buffer.data(), last, number, std::chars_format::fixed, fraction);
    return std::string(buffer.data(), made.ptr);
}

#endif

// The value type refuses a non-finite double, but a consumer can hand one to the public print_double directly. Both
// spellings assume a decimal exponent, so the guard sits here rather than inside either.
std::string print_double_shortest(double number)
{
    if(std::isfinite(number))
        return print_finite_shortest(number);
    if(std::isnan(number))
        return "nan";
    return number < 0.0 ? "-inf" : "inf";
}

// The largest real has 309 digits; at precision zero both spellings print the exact value.
std::string integral_digits(double number)
{
    std::array<char, 330> buffer{};
#if MEIOS_HAS_FLOAT_CHARCONV
    const std::to_chars_result made =
        std::to_chars(buffer.data(), buffer.data() + buffer.size(), number, std::chars_format::fixed, 0);
    return std::string(buffer.data(), made.ptr);
#else
    const int written = snprintf_c_locale(buffer.data(), buffer.size(), false, 0, number);
    return std::string(buffer.data(), buffer.data() + written);
#endif
}

}
