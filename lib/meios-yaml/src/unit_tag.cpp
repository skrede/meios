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

// xacro evaluates a tagged text as a Python expression; a numeric literal reads alike either way, so only other
// text reaches the lent evaluator, and one that declines leaves a name, a call or an operator refused loudly.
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

unit_operand operand_of(std::string_view text, const unit_operand_evaluator &operands)
{
    if(const std::optional<double> literal = numeric_literal(text))
        return unit_operand{ *literal, unit_operand_answer::evaluated };
    return operands.evaluate(text);
}

}

scalar_result resolve_unit_tag(std::string_view text, std::string_view tag, const unit_operand_evaluator &operands)
{
    const std::optional<double> constant = conversion_for(tag);
    if(!constant)
        return rejects("an unsupported tag '" + std::string(tag) + '\'');
    const unit_operand operand = operand_of(text, operands);
    if(operand.answer == unit_operand_answer::refused)
        return reported();
    if(operand.answer == unit_operand_answer::declined)
        return declines("a '" + std::string(tag) + "' value that is not a finite numeric literal");
    const std::optional<value> converted = value::make_real(operand.magnitude * *constant);
    if(!converted)
        return rejects("a tagged quantity that is not a finite number");
    return yields(*converted);
}

}
