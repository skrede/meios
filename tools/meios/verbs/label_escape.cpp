#include "label_escape.h"

#include "meios/detail/utf8.h"
#include "meios/detail/escaped_controls.h"

#include <string>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace meios::cli
{

namespace
{

// A terminal may act on U+0080..U+009F as on the escape sequences they stand for. A stray byte above 0x9F is a letter of
// the ANSI code page in a Windows path.
bool is_control(const detail::utf8_point &point, char raw)
{
    if(point.value == detail::malformed_utf8)
        return static_cast<std::uint8_t>(raw) <= 0x9F;
    return point.value < 0x20 || point.value == 0x7F || detail::escaped_point(point.value);
}

std::string_view escaped_in_dot(char raw)
{
    switch(raw)
    {
        case '"':  return "\\\"";
        case '\\': return "\\\\";
        case '\n': return "\\n";
        case '\r': return "\\r";
        case '\t': return "\\t";
        default:   return {};
    }
}

}

std::string escape_dot(std::string_view name)
{
    std::string out;
    for(std::size_t at = 0; at < name.size();)
    {
        const detail::utf8_point point = detail::decode_utf8(name, at);
        const std::string_view escaped = escaped_in_dot(name[at]);
        if(!escaped.empty())
            out += escaped;
        else if(!is_control(point, name[at]))
            out += name.substr(at, point.length);
        at += point.length;
    }
    return out;
}

std::string escape_ascii(std::string_view name)
{
    std::string out;
    for(std::size_t at = 0; at < name.size();)
    {
        const detail::utf8_point point = detail::decode_utf8(name, at);
        if(is_control(point, name[at]))
            out += '?';
        else
            out += name.substr(at, point.length);
        at += point.length;
    }
    return out;
}

}
