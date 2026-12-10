#include "numeric_detail.h"

#include <cmath>
#include <string>
#include <cstddef>
#include <cstdint>
#include <charconv>
#include <system_error>

namespace meios::detail
{

namespace
{

// A finite real below 2^e has at most e * log10(2) + 1 whole decimal digits; the bound rounds that up.
std::size_t whole_digits(double number)
{
    int binary = 0;
    std::frexp(number, &binary);
    return binary > 0 ? static_cast<std::size_t>(binary) * 30103 / 100000 + 2 : 1;
}

// Sign, point, an exponent of up to three digits with its sign, and the terminator snprintf writes.
constexpr std::size_t spelling_overhead = 8;

std::string print_at(double number, std::int32_t precision, bool scientific, std::size_t size)
{
    std::string buffer(size, '\0');
#if MEIOS_HAS_FLOAT_CHARCONV
    const std::chars_format form = scientific ? std::chars_format::scientific : std::chars_format::fixed;
    const std::to_chars_result made = std::to_chars(buffer.data(), buffer.data() + buffer.size(), number, form, precision);
    if(made.ec != std::errc{})
        return std::string();
    buffer.resize(static_cast<std::size_t>(made.ptr - buffer.data()));
#else
    const int written = snprintf_c_locale(buffer.data(), buffer.size(), scientific, precision, number);
    if(written < 0 || static_cast<std::size_t>(written) >= buffer.size())
        return std::string();
    buffer.resize(static_cast<std::size_t>(written));
#endif
    return buffer;
}

}

std::string print_fixed(double number, std::int32_t precision)
{
    const std::size_t size = whole_digits(number) + static_cast<std::size_t>(precision) + spelling_overhead;
    return print_at(number, precision, false, size);
}

std::string print_scientific(double number, std::int32_t precision)
{
    return print_at(number, precision, true, static_cast<std::size_t>(precision) + 1 + spelling_overhead);
}

}
