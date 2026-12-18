#include "scalar_shapes.h"
#include "scalar_resolver.h"
#include "timestamp_shape.h"

#include "meios/xacro/value.h"
#include "meios/xacro/detail/numeric.h"
#include "meios/xacro/detail/wide_integer.h"

#include <limits>
#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <charconv>
#include <optional>
#include <algorithm>
#include <string_view>
#include <system_error>

namespace meios::detail
{
namespace
{

std::string without_separators(std::string_view text)
{
    std::string cleaned(text);
    std::erase(cleaned, '_');
    // from_chars accepts a minus sign and refuses a plus one, in every base.
    if(!cleaned.empty() && cleaned.front() == '+')
        cleaned.erase(cleaned.begin());
    return cleaned;
}

scalar_result real_from(std::string_view text)
{
    const std::string cleaned = without_separators(text);
    bool ok = false;
    const double number = parse_double(cleaned, ok);
    // The spelling already matched the float pattern, so parse_double refuses only a magnitude outside double's range.
    return yields(value{ ok ? number : out_of_range_real(cleaned) });
}

// PyYAML reads every NaN spelling as one shared object, so a NaN carries no sign.
double non_finite_from(std::string_view text)
{
    const std::size_t dot = text.find('.');
    if(text[dot + 1] == 'n' || text[dot + 1] == 'N')
        return std::numeric_limits<double>::quiet_NaN();
    return text.front() == '-' ? -std::numeric_limits<double>::infinity() : std::numeric_limits<double>::infinity();
}

std::uint32_t digit_of(char c)
{
    if(c >= '0' && c <= '9') return static_cast<std::uint32_t>(c - '0');
    return static_cast<std::uint32_t>((c | 0x20) - 'a' + 10);
}

std::string spelled(const std::vector<std::uint32_t> &limbs)
{
    std::string text = std::to_string(limbs.back());
    for(std::size_t at = limbs.size() - 1; at > 0; --at)
    {
        const std::string part = std::to_string(limbs[at - 1]);
        text += std::string(9 - part.size(), '0') + part;
    }
    return text;
}

// Schoolbook base conversion into limbs of nine decimal digits, least significant first; it stops once the
// value has more limbs than the digit ceiling allows, which bounds the work of an arbitrarily long spelling.
std::optional<std::string> decimal_digits(std::string_view digits, std::int32_t base)
{
    constexpr std::uint64_t limb_base = 1'000'000'000;
    std::vector<std::uint32_t> limbs{ 0 };
    for(char c : digits)
    {
        std::uint64_t carry = digit_of(c);
        for(std::uint32_t &limb : limbs)
        {
            const std::uint64_t next = limb * static_cast<std::uint64_t>(base) + carry;
            limb = static_cast<std::uint32_t>(next % limb_base);
            carry = next / limb_base;
        }
        if(carry != 0) limbs.push_back(static_cast<std::uint32_t>(carry));
        if(limbs.size() > wide_digit_ceiling / 9 + 1) return std::nullopt;
    }
    return spelled(limbs);
}

scalar_result wide_from(bool negative, std::string_view digits, std::int32_t base)
{
    const std::optional<std::string> decimal = decimal_digits(digits, base);
    const std::optional<wide_integer> wide = decimal ? wide_integer::from_spelling((negative ? "-" : "") + *decimal) : std::nullopt;
    if(!wide)
        return declines("an integer of more than " + std::to_string(wide_digit_ceiling) + " digits");
    return yields(value{ *wide });
}

scalar_result integer_from(std::string_view text, const integer_shape &shape)
{
    const bool negative = text[0] == '-';
    const std::string digits = without_separators(text.substr(shape.first_digit));
    const std::string cleaned = (negative ? "-" : "") + digits;
    std::int64_t number = 0;
    const char *last = cleaned.data() + cleaned.size();
    const std::from_chars_result read = std::from_chars(cleaned.data(), last, number, shape.base);
    if(read.ec == std::errc::result_out_of_range)
        return wide_from(negative, digits, shape.base);
    if(read.ec != std::errc{} || read.ptr != last)
        return rejects("a number this evaluator cannot read");
    return yields(value{ number });
}

// The classes and their order reproduce PyYAML's implicit resolver, through which xacro loads auxiliary
// documents: the float class precedes the integer one, and both precede the timestamp and text.
scalar_result resolve_plain(std::string_view text)
{
    if(const std::optional<bool> flag = boolean_shape(text))
        return yields(value{ *flag });
    if(sexagesimal_shape(text))
        return declines("a sexagesimal number '" + std::string(text) + '\'');
    if(non_finite_shape(text))
        return yields(value{ non_finite_from(text) });
    if(float_shape(text))
        return real_from(text);
    if(const std::optional<integer_shape> shape = integer_spelling(text))
        return integer_from(text, *shape);
    if(null_shape(text))
        return yields(value{});
    if(const std::optional<timestamp_parse> shape = timestamp_shape(text))
        return shape->stamp ? yields(value{ *shape->stamp }) : rejects("a date or time that does not exist, '" + std::string(text) + '\'');
    return yields(value{ std::string(text) });
}

}

scalar_result resolve_scalar(std::string_view text, std::string_view tag, const unit_operand_evaluator &operands)
{
    // A quoted, literal or folded scalar never resolves implicitly, and the
    // non-specific tag is the only place that distinction survives into the node stream.
    if(tag == "!" || tag == str_tag)
        return yields(value{ std::string(text) });
    if(tag != "?")
        return resolve_unit_tag(text, tag, operands);
    return resolve_plain(text);
}

}
