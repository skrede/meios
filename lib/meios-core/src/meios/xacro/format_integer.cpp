#include "big_integer.h"
#include "eval_format.h"
#include "eval_parser.h"
#include "format_spec.h"
#include "eval_session.h"
#include "numeric_detail.h"
#include "eval_numeric_ops.h"

#include "meios/xacro/value.h"
#include "meios/xacro/value_render.h"

#include "meios/detail/article.h"

#include <array>
#include <cmath>
#include <string>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <charconv>
#include <optional>
#include <algorithm>
#include <string_view>

namespace meios::detail
{

namespace
{

struct signed_digits
{
    bool negative;
    std::string digits;
};

std::uint32_t radix_of(char conversion)
{
    return conversion == 'o' ? 8 : conversion == 'x' || conversion == 'X' ? 16 : 10;
}

signed_digits narrow_digits(std::int64_t number, std::uint32_t radix)
{
    const std::uint64_t magnitude = number < 0 ? 0 - static_cast<std::uint64_t>(number) : static_cast<std::uint64_t>(number);
    std::array<char, 24> buffer{};
    const std::to_chars_result made = std::to_chars(buffer.data(), buffer.data() + buffer.size(), magnitude, static_cast<int>(radix));
    return signed_digits{ number < 0, std::string(buffer.data(), made.ptr) };
}

signed_digits split_sign(std::string spelling)
{
    const bool negative = spelling.starts_with('-');
    return signed_digits{ negative, negative ? spelling.substr(1) : std::move(spelling) };
}

std::optional<signed_digits> wide_digits(parser &p, const value &operand, std::uint32_t radix)
{
    if(radix == 10)
        return split_sign(operand.wide()->spelling());
    if(!admits_digits(p, operand))
        return std::nullopt;
    const big_integer number = big_integer_of(operand);
    return signed_digits{ number.negative(), number.power_of_two_spelling(radix == 8 ? 3 : 4) };
}

// A real's integer part past 2^63 is written with every digit of its exact value, as Python's int() keeps them.
std::optional<signed_digits> truncated_digits(parser &p, char conversion, double number)
{
    if(!std::isfinite(number))
    {
        p.fail("the '" + std::string(1, conversion) + "' conversion takes the integer part of a finite real, not " + (std::isnan(number) ? "a NaN" : "an infinity"));
        return std::nullopt;
    }
    const double whole = std::trunc(number);
    if(const std::optional<std::int64_t> narrow = int_from_double(whole))
        return narrow_digits(*narrow, 10);
    return split_sign(integral_digits(whole));
}

std::optional<signed_digits> digits_of(parser &p, char conversion, const value &operand)
{
    const std::uint32_t radix = radix_of(conversion);
    if(is_int(operand))
        return narrow_digits(*as_int(operand), radix);
    if(operand.kind() == value_kind::wide_integer)
        return wide_digits(p, operand, radix);
    if(operand.kind() == value_kind::real && radix == 10)
        return truncated_digits(p, conversion, *operand.real());
    const std::string wanted = radix == 10 ? "a number" : "an integer";
    p.fail("the '" + std::string(1, conversion) + "' conversion formats " + wanted + ", not " + with_article(kind_name(operand.kind())));
    return std::nullopt;
}

std::string lead_of(const format_spec &spec, bool negative)
{
    std::string lead = negative ? "-" : spec.flags.plus ? "+" : spec.flags.space ? " " : "";
    if(spec.flags.alternate && spec.conversion != 'd' && spec.conversion != 'i' && spec.conversion != 'u')
        lead += spec.conversion == 'o' ? "0o" : spec.conversion == 'X' ? "0X" : "0x";
    return lead;
}

// Python's zero flag pads between the sign and prefix and the digits, and it holds alongside a precision.
std::string laid_out(const format_spec &spec, const std::string &lead, const std::string &digits)
{
    const std::size_t length = lead.size() + digits.size();
    const std::size_t fill = static_cast<std::size_t>(spec.width) > length ? static_cast<std::size_t>(spec.width) - length : 0;
    if(spec.flags.left)
        return lead + digits + std::string(fill, ' ');
    if(spec.flags.zero)
        return lead + std::string(fill, '0') + digits;
    return std::string(fill, ' ') + lead + digits;
}

}

std::optional<std::string> format_integer(parser &p, const format_spec &spec, const value &operand)
{
    std::optional<signed_digits> number = digits_of(p, spec.conversion, operand);
    if(!number)
        return std::nullopt;
    const std::string lead = lead_of(spec, number->negative);
    const auto precision = static_cast<std::size_t>(spec.precision.value_or(0));
    const std::size_t body = std::max(precision, number->digits.size());
    if(!p.session.admits_string_length(std::max(static_cast<std::size_t>(spec.width), lead.size() + body), p.log, p.anchor))
    {
        p.refuse_exhausted();
        return std::nullopt;
    }
    std::string &digits = number->digits;
    if(spec.conversion == 'X')
        std::transform(digits.begin(), digits.end(), digits.begin(), [](char c) { return c >= 'a' && c <= 'f' ? static_cast<char>(c - 'a' + 'A') : c; });
    digits.insert(0, body - digits.size(), '0');
    return laid_out(spec, lead, digits);
}

}
