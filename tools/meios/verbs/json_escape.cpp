#include "json_escape.h"

#include "meios/detail/utf8.h"
#include "meios/detail/escaped_controls.h"

#include <string>
#include <cstddef>
#include <string_view>

namespace meios::cli
{

std::string json_escape(std::string_view text)
{
    std::string out;
    for(std::size_t at = 0; at < text.size();)
    {
        const detail::utf8_point one = detail::decode_utf8(text, at);
        if(one.value == detail::malformed_utf8)
            out += "\\ufffd";
        else if(one.value == '"' || one.value == '\\')
            out += {'\\', text[at]};
        else if(one.value < 0x20 || one.value == 0x7F || detail::escaped_point(one.value))
            detail::append_visible_point(out, one.value);
        else
            out += text.substr(at, one.length);
        at += one.length;
    }
    return out;
}

}
