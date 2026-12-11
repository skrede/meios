#include "eval_format.h"
#include "eval_parser.h"
#include "format_spec.h"
#include "eval_numeric_ops.h"

#include "meios/xacro/value.h"

#include <string>
#include <cstddef>
#include <utility>
#include <optional>
#include <string_view>

namespace meios::detail
{

namespace
{

constexpr std::string_view real_conversions = "fFeEgG";
constexpr std::string_view integer_conversions = "diuxXo";
constexpr std::string_view text_conversions = "sc";
constexpr std::string_view other_conversions = "ra";
constexpr std::size_t refused = std::string_view::npos;

struct format_walk
{
    std::string out;
    bool converted;
};

std::string spelled_letter(char letter)
{
    if(letter > ' ' && letter < '\x7f')
        return std::string("'") + letter + "' ";
    return "this ";
}

value refuse_spec(parser &p, spec_fault fault, const value &operand)
{
    if(fault == spec_fault::truncated)
        return p.fail("the format string ends inside a conversion");
    if(fault == spec_fault::too_large)
        return p.fail("a format width or precision past 2147483647 does not size a field");
    if(fault == spec_fault::starred)
        return p.fail("a '*' width or precision takes its value from an argument list, which a single operand does not supply");
    if(operand.kind() == value_kind::mapping)
        return p.fail_unsupported("a conversion naming a key of its mapping operand is not formatted by the built-in evaluator — use eval-python");
    return p.fail("a conversion naming a key needs a mapping operand");
}

bool one_of(std::string_view letters, char conversion)
{
    return conversion != '\0' && letters.find(conversion) != std::string_view::npos;
}

std::optional<std::string> convert(parser &p, const format_spec &spec, const value &operand)
{
    if(one_of(real_conversions, spec.conversion))
        return format_real(p, spec, operand);
    if(one_of(integer_conversions, spec.conversion))
        return format_integer(p, spec, operand);
    if(one_of(text_conversions, spec.conversion))
        return format_string(p, spec, operand);
    if(one_of(other_conversions, spec.conversion))
        p.fail_unsupported("the " + spelled_letter(spec.conversion) + "conversion is not formatted by the built-in evaluator — use eval-python");
    else
        p.fail(spelled_letter(spec.conversion) + "is not a format conversion");
    return std::nullopt;
}

std::size_t take_conversion(parser &p, std::string_view format, std::size_t at, const value &operand, format_walk &walk)
{
    const format_spec spec = read_format_spec(format, at);
    if(spec.fault != spec_fault::none)
    {
        refuse_spec(p, spec.fault, operand);
        return refused;
    }
    if(walk.converted)
    {
        p.fail("the format string holds more conversions than its one operand fills");
        return refused;
    }
    walk.converted = true;
    const std::optional<std::string> field = convert(p, spec, operand);
    if(!field)
        return refused;
    walk.out += *field;
    return spec.end;
}

bool may_go_unconverted(const value &operand)
{
    return operand.kind() == value_kind::sequence || operand.kind() == value_kind::mapping;
}

}

value format_text(parser &p, const std::string &format, const value &operand)
{
    format_walk walk{ std::string(), false };
    for(std::size_t at = 0; p.ok && at < format.size();)
    {
        const std::size_t mark = format.find('%', at);
        walk.out.append(format, at, mark == std::string::npos ? std::string::npos : mark - at);
        if(mark == std::string::npos)
            break;
        const bool escaped = mark + 1 < format.size() && format[mark + 1] == '%';
        if(escaped)
            walk.out += '%';
        at = escaped ? mark + 2 : take_conversion(p, format, mark + 1, operand, walk);
    }
    if(!p.ok)
        return value{};
    if(!walk.converted && !may_go_unconverted(operand))
        return p.fail("the format string has no conversion for its operand");
    return text_result(p, std::move(walk.out));
}

}
