#include "expand_context.h"
#include "structural_detail.h"

#include "meios/detail/utf8.h"

#include "meios/diagnostic/diagnostic_code.h"

#include <pugixml.hpp>

#include <string>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <string_view>

namespace meios::detail
{

namespace
{

std::string code_point_name(char32_t point)
{
    constexpr std::string_view digits = "0123456789ABCDEF";
    std::string hex;
    for(std::uint32_t rest = point; rest != 0 || hex.size() < 4; rest >>= 4)
        hex.insert(hex.begin(), digits[rest & 0xF]);
    return "U+" + hex;
}

}

bool xml_text_ok(expand_ctx &ctx, pugi::xml_node in, std::string_view what, std::string_view text)
{
    for(std::size_t at = 0; at < text.size();)
    {
        const utf8_point point = decode_utf8(text, at);
        if(point.value != malformed_utf8 && !xml_char(point.value))
            return fail(ctx, in, diagnostic_code::xacro_structural_error,
                        std::string(what) + " holds " + code_point_name(point.value) + ", a character XML 1.0 does not allow");
        at += point.length;
    }
    return true;
}

// Only an injected backend writes marker bytes, so only then are they erased: code points 1-4 stay erased under
// eval-python until values cross typed, and refuse under the built-in evaluator like any other forbidden character.
std::string written_text(expand_ctx &ctx, pugi::xml_node in, std::string_view what, std::string text, bool &ok)
{
    if(!ok)
        return text;
    if(ctx.backend)
        text = strip_container_marker(std::move(text));
    ok = xml_text_ok(ctx, in, what, text);
    return text;
}

}
