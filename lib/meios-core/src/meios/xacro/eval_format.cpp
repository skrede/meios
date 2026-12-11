#include "eval_format.h"
#include "eval_parser.h"
#include "format_spec.h"
#include "format_operands.h"
#include "eval_numeric_ops.h"

#include "meios/xacro/value.h"

#include <span>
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
constexpr std::string_view text_conversions = "scra";
constexpr std::size_t refused = std::string_view::npos;

std::string spelled_letter(char letter)
{
    if(letter > ' ' && letter < '\x7f')
        return std::string("'") + letter + "' ";
    return "this ";
}

void refuse_spec(parser &p, spec_fault fault)
{
    if(fault == spec_fault::truncated)
        p.fail("the format string ends inside a conversion");
    else
        p.fail(std::string(oversized_count));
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
    p.fail(spelled_letter(spec.conversion) + "is not a format conversion");
    return std::nullopt;
}

std::size_t take_conversion(parser &p, std::string_view format, std::size_t at, format_operands &operands, std::string &out)
{
    format_spec spec = read_format_spec(format, at);
    if(spec.fault != spec_fault::none)
    {
        refuse_spec(p, spec.fault);
        return refused;
    }
    const std::optional<value> operand = conversion_operand(p, spec, operands);
    const std::optional<std::string> field = operand ? convert(p, spec, *operand) : std::nullopt;
    if(!field)
        return refused;
    out += *field;
    return spec.end;
}

value format_walk(parser &p, std::string_view format, format_operands operands)
{
    std::string out;
    for(std::size_t at = 0; p.ok && at < format.size();)
    {
        const std::size_t mark = format.find('%', at);
        out.append(format.substr(at, mark == std::string_view::npos ? std::string_view::npos : mark - at));
        if(mark == std::string_view::npos)
            break;
        const bool escaped = mark + 1 < format.size() && format[mark + 1] == '%';
        if(escaped)
            out += '%';
        at = escaped ? mark + 2 : take_conversion(p, format, mark + 1, operands, out);
    }
    if(!p.ok || !all_taken(p, operands))
        return value{};
    return text_result(p, std::move(out));
}

}

value format_text(parser &p, const std::string &format, const value &operand)
{
    return format_walk(p, format, single_operand(operand));
}

value format_text(parser &p, const std::string &format, std::span<const value> listed)
{
    return format_walk(p, format, listed_operands(listed));
}

}
