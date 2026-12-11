#include "format_spec.h"

#include <limits>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <algorithm>
#include <string_view>

namespace meios::detail
{

namespace
{

constexpr std::int64_t count_ceiling = std::int64_t{ std::numeric_limits<std::int32_t>::max() };

bool take_flag(format_flags &flags, char c)
{
    switch(c)
    {
    case '-':
        return flags.left = true;
    case '+':
        return flags.plus = true;
    case ' ':
        return flags.space = true;
    case '#':
        return flags.alternate = true;
    case '0':
        return flags.zero = true;
    default:
        return false;
    }
}

// Saturates one past the 32-bit range, so a run of digits however long reads as too large rather than wrapping.
std::int64_t read_count(std::string_view format, std::size_t &at)
{
    std::int64_t count = 0;
    for(; at < format.size() && format[at] >= '0' && format[at] <= '9'; ++at)
        count = std::min(count_ceiling + 1, count * 10 + (format[at] - '0'));
    return count;
}

bool at_char(std::string_view format, std::size_t at, char c)
{
    return at < format.size() && format[at] == c;
}

format_spec faulted(format_spec spec, spec_fault fault)
{
    spec.fault = fault;
    return spec;
}

// The letter after an optional length modifier ends the conversion; a format ending before it is truncated.
format_spec read_letter(format_spec spec, std::string_view format, std::size_t at)
{
    if(at < format.size() && (format[at] == 'h' || format[at] == 'l' || format[at] == 'L'))
        ++at;
    if(at >= format.size())
        return faulted(spec, spec_fault::truncated);
    spec.conversion = format[at];
    spec.end = at + 1;
    return spec;
}

// A '*' stands where a count would, and no digits are read after it.
std::int64_t read_count_or_star(std::string_view format, std::size_t &at, bool &starred)
{
    starred = at_char(format, at, '*');
    if(!starred)
        return read_count(format, at);
    ++at;
    return 0;
}

format_spec read_counts(format_spec spec, std::string_view format, std::size_t at)
{
    const std::int64_t width = read_count_or_star(format, at, spec.starred_width);
    std::optional<std::int64_t> precision;
    if(at_char(format, at, '.'))
        precision = read_count_or_star(format, ++at, spec.starred_precision);
    spec = read_letter(spec, format, at);
    if(spec.fault != spec_fault::none)
        return spec;
    if(width > count_ceiling || precision.value_or(0) > count_ceiling)
        return faulted(spec, spec_fault::too_large);
    spec.width = static_cast<std::int32_t>(width);
    spec.precision = precision ? std::optional<std::int32_t>(static_cast<std::int32_t>(*precision)) : std::nullopt;
    return spec;
}

// Parentheses nest inside a key, so the key ends at the parenthesis that balances its opening one.
format_spec read_key(format_spec spec, std::string_view format, std::size_t &at)
{
    const std::size_t first = ++at;
    std::int64_t depth = 1;
    for(; at < format.size() && depth > 0; ++at)
        depth += format[at] == '(' ? 1 : format[at] == ')' ? -1 : 0;
    if(depth > 0)
        return faulted(spec, spec_fault::truncated);
    spec.key = format.substr(first, at - 1 - first);
    return spec;
}

}

format_spec read_format_spec(std::string_view format, std::size_t at)
{
    format_spec spec{ format_flags{ false, false, false, false, false }, 0, std::nullopt, std::nullopt, false, false, '\0', at, spec_fault::none };
    if(at_char(format, at, '('))
        spec = read_key(spec, format, at);
    if(spec.fault != spec_fault::none)
        return spec;
    while(at < format.size() && take_flag(spec.flags, format[at]))
        ++at;
    return read_counts(spec, format, at);
}

}
