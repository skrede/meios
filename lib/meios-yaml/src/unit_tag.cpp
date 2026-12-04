#include "scalar_resolver.h"

#include "meios/xacro/value.h"
#include "meios/xacro/detail/numeric.h"

#include <string>
#include <numbers>
#include <optional>
#include <string_view>

namespace meios::detail
{
namespace
{

// A tagged angle is multiplied by a constant, as xacro does, rather than converted by a library function:
// the two agree on every operand measured, but only the multiplication reproduces xacro in general.
constexpr double pi_over_180 = std::numbers::pi / 180.0;

struct unit_conversion
{
    std::string_view tag;
    double constant;
};

// Closed at the six unit tags xacro registers, with no default arm: any other spelling refuses rather than
// reaching a conversion by accident.
constexpr unit_conversion conversions[] = { { "!radians", 1.0 },
                                            { "!degrees", pi_over_180 },
                                            { "!meters", 1.0 },
                                            { "!millimeters", 0.001 },
                                            { "!foot", 0.3048 },
                                            { "!inches", 0.0254 } };

std::optional<double> conversion_for(std::string_view tag)
{
    for(const unit_conversion &one : conversions)
    {
        if(one.tag == tag)
            return one.constant;
    }
    return std::nullopt;
}

// xacro evaluates a tagged text as a Python expression; this accepts only a numeric literal, so a name, a
// call or an operator refuses loudly rather than being approximated.
std::optional<double> numeric_literal(std::string_view text)
{
    if(text.empty() || text.find_first_not_of("+-.0123456789eE") != std::string_view::npos)
        return std::nullopt;
    std::string cleaned(text);
    if(cleaned.front() == '+')
        cleaned.erase(cleaned.begin());
    bool ok = false;
    const double number = parse_double(cleaned, ok);
    return ok ? std::optional<double>(number) : std::nullopt;
}

}

scalar_result resolve_unit_tag(std::string_view text, std::string_view tag)
{
    const std::optional<double> constant = conversion_for(tag);
    if(!constant)
        return rejects("an unsupported tag '" + std::string(tag) + '\'');
    const std::optional<double> literal = numeric_literal(text);
    if(!literal)
        return declines("a '" + std::string(tag) + "' value that is not a finite numeric literal");
    const std::optional<value> converted = value::make_real(*literal * *constant);
    if(!converted)
        return rejects("a tagged quantity that is not a finite number");
    return yields(*converted);
}

}
