#include "eval_parser.h"
#include "format_spec.h"
#include "eval_equality.h"
#include "eval_keys_view.h"
#include "format_operands.h"

#include "meios/xacro/value.h"

#include "meios/diagnostic/diagnostic_code.h"

#include <span>
#include <limits>
#include <string>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

namespace meios::detail
{

namespace
{

constexpr std::int64_t count_ceiling = std::int64_t{ std::numeric_limits<std::int32_t>::max() };

std::string list_phrase(std::int64_t count)
{
    if(count == 0)
        return "its empty argument list";
    return "its argument list of " + std::to_string(count) + (count == 1 ? " value" : " values");
}

void refuse_short(parser &p, const format_operands &operands)
{
    if(operands.keyed)
        p.fail("a conversion naming a key takes that key's value alone, leaving none for a '*' or a conversion without a key");
    else if(operands.count < 0)
        p.fail("the format string holds more conversions than its one operand fills");
    else
        p.fail("the format string holds more conversions than " + list_phrase(operands.count) + " fills");
}

std::optional<value> take(parser &p, format_operands &operands)
{
    if(operands.next >= operands.count)
    {
        refuse_short(p, operands);
        return std::nullopt;
    }
    const std::int64_t at = operands.next++;
    return operands.count < 0 ? operands.single : operands.listed[static_cast<std::size_t>(at)];
}

bool take_key(parser &p, std::string_view key, format_operands &operands)
{
    if(!operands.mapping || operands.mapping->kind() != value_kind::mapping)
    {
        p.fail("a conversion naming a key needs a mapping operand" + (operands.single.is_keys_view() ? ", not " + named_kind(operands.single) : std::string()));
        return false;
    }
    const std::optional<value> found = operands.mapping->at(key);
    if(!found)
    {
        p.fail("the mapping operand has no key '" + std::string(key) + "'", diagnostic_code::undefined_property);
        return false;
    }
    operands = format_operands{ {}, operands.mapping, *found, -2, -1, true };
    return true;
}

// The bounds are ±2147483647, so a width's magnitude and a precision both fit the 32-bit count of a literal one.
std::optional<std::int64_t> star_count(parser &p, format_operands &operands)
{
    const std::optional<value> taken = take(p, operands);
    if(!taken)
        return std::nullopt;
    if(!is_int(*taken) && taken->kind() != value_kind::wide_integer)
        p.fail("a '*' width or precision takes an integer, not " + named_kind(*taken));
    else if(!is_int(*taken) || *as_int(*taken) < -count_ceiling || *as_int(*taken) > count_ceiling)
        p.fail(std::string(oversized_count));
    if(!p.ok)
        return std::nullopt;
    return as_int(*taken);
}

// A negative width left-justifies its field and a negative precision reads as zero, as CPython reads them.
bool fill_stars(parser &p, format_spec &spec, format_operands &operands)
{
    if(spec.starred_width)
    {
        const std::optional<std::int64_t> width = star_count(p, operands);
        if(!width)
            return false;
        spec.flags.left = spec.flags.left || *width < 0;
        spec.width = static_cast<std::int32_t>(*width < 0 ? -*width : *width);
    }
    if(!spec.starred_precision)
        return true;
    const std::optional<std::int64_t> precision = star_count(p, operands);
    if(precision)
        spec.precision = static_cast<std::int32_t>(*precision < 0 ? 0 : *precision);
    return precision.has_value();
}

}

format_operands single_operand(const value &operand)
{
    const bool untaken = holds_container(operand) && !operand.is_keys_view();
    return format_operands{ {}, untaken ? std::optional<value>(operand) : std::nullopt, operand, -2, -1, false };
}

format_operands listed_operands(std::span<const value> values)
{
    return format_operands{ values, std::nullopt, value{}, 0, static_cast<std::int64_t>(values.size()), false };
}

std::optional<value> conversion_operand(parser &p, format_spec &spec, format_operands &operands)
{
    if(spec.key && !take_key(p, *spec.key, operands))
        return std::nullopt;
    if(!fill_stars(p, spec, operands))
        return std::nullopt;
    return take(p, operands);
}

bool all_taken(parser &p, const format_operands &operands)
{
    if(operands.next >= operands.count || operands.mapping)
        return true;
    if(operands.count < 0)
        p.fail("the format string has no conversion for " + (operands.single.is_keys_view() ? named_kind(operands.single) : std::string("its operand")));
    else
        p.fail("the format string converts fewer values than " + list_phrase(operands.count) + " holds");
    return false;
}

}
