#include "document_encoding.h"

#include <string>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace meios::detail
{
namespace
{

constexpr std::uint32_t replacement  = 0xFFFDu;
constexpr std::uint32_t end_of_input = 0x04u;

struct layout
{
    std::size_t width;
    bool little;
    std::size_t skip;
};

bool byte_is(std::string_view bytes, std::size_t at, std::uint8_t want)
{
    return at < bytes.size() && static_cast<std::uint8_t>(bytes[at]) == want;
}

bool plain(std::string_view bytes, std::size_t at)
{
    if(at >= bytes.size())
        return false;
    const std::uint8_t one = static_cast<std::uint8_t>(bytes[at]);
    return one != 0x00 && one != 0xBB && one != 0xBF && one != 0xEF && one != 0xFE && one != 0xFF;
}

// The encoding is decided as yaml-cpp's stream intro decides it: by a byte-order mark, or by where
// zero bytes fall among the first four.
layout detected(std::string_view bytes)
{
    if(bytes.starts_with(std::string_view("\0\0\xFE\xFF", 4)))
        return layout{4, false, 4};
    if(bytes.starts_with(std::string_view("\0\0\0", 3)))
        return layout{4, false, 0};
    if(byte_is(bytes, 0, 0x00) && plain(bytes, 1))
        return layout{2, false, 0};
    if(bytes.starts_with("\xFE\xFF"))
        return layout{2, false, 2};
    if(bytes.starts_with(std::string_view("\xFF\xFE\0\0", 4)))
        return layout{4, true, 4};
    if(bytes.starts_with("\xFF\xFE"))
        return layout{2, true, 2};
    if(plain(bytes, 0) && byte_is(bytes, 1, 0x00))
        return layout{byte_is(bytes, 2, 0x00) && byte_is(bytes, 3, 0x00) ? 4u : 2u, true, 0};
    return layout{1, false, bytes.starts_with("\xEF\xBB\xBF") ? 3u : 0u};
}

std::uint32_t unit_at(std::string_view bytes, std::size_t at, const layout &as)
{
    std::uint32_t unit = 0;
    for(std::size_t one = 0; one < as.width; ++one)
        unit = (unit << 8) | static_cast<std::uint8_t>(bytes[as.little ? at + as.width - 1 - one : at + one]);
    return unit;
}

// The parser's patterns match U+0004 as the end of its input, so a decoded U+0004 is written as U+FFFD
// and cannot cut the text after it short.
void append(std::string &out, std::uint32_t point)
{
    constexpr std::uint8_t lead[]      = {0x00, 0xC0, 0xE0, 0xF0};
    constexpr std::uint8_t lead_bits[] = {0x7F, 0x1F, 0x0F, 0x07};
    point                              = point == end_of_input ? replacement : point;
    const std::size_t extra            = point < 0x80u ? 0 : point < 0x800u ? 1 : point < 0x10000u ? 2 : 3;
    out.push_back(static_cast<char>(lead[extra] | ((point >> (6 * extra)) & lead_bits[extra])));
    for(std::size_t at = extra; at > 0; --at)
        out.push_back(static_cast<char>(0x80u | ((point >> (6 * (at - 1))) & 0x3Fu)));
}

bool is_high(std::uint32_t unit)
{
    return unit >= 0xD800u && unit < 0xDC00u;
}

bool is_low(std::uint32_t unit)
{
    return unit >= 0xDC00u && unit < 0xE000u;
}

bool is_scalar_value(std::uint32_t unit)
{
    return unit < 0xD800u || (unit >= 0xE000u && unit <= 0x10FFFFu);
}

std::size_t after_high(std::string &out, std::string_view bytes, std::size_t at, const layout &as, std::uint32_t high)
{
    const std::uint32_t next = at + 2 <= bytes.size() ? unit_at(bytes, at, as) : 0u;
    if(!is_low(next))
    {
        append(out, replacement);
        return at;
    }
    append(out, 0x10000u + ((high & 0x3FFu) << 10) + (next & 0x3FFu));
    return at + 2;
}

// An ill-formed unit, an unpaired surrogate or a UTF-32 unit outside the code space, becomes U+FFFD and
// the unit after it is decoded as itself: UTF-8 cannot carry a surrogate (RFC 3629), and U+FFFD stands
// for each ill-formed unit as the Unicode Standard's substitution practice (chapter 3) has it.
std::string transcoded(std::string_view bytes, const layout &as)
{
    std::string out;
    std::size_t at = as.skip;
    while(at + as.width <= bytes.size())
    {
        const std::uint32_t unit = unit_at(bytes, at, as);
        at += as.width;
        if(as.width == 2 && is_high(unit))
            at = after_high(out, bytes, at, as, unit);
        else
            append(out, is_scalar_value(unit) ? unit : replacement);
    }
    return out;
}

}

std::string utf8_text(std::string_view bytes)
{
    const layout as = detected(bytes);
    if(as.width == 1)
        return std::string(bytes.substr(as.skip));
    return transcoded(bytes, as);
}

// The parser drops one leading mark and counts positions after it, so a text handed behind exactly
// one mark keeps every position an index into the text the builder checks, and a second mark or a
// zero byte is read as the text's content rather than judged as an encoding again.
std::string parser_input(std::string_view text)
{
    return "\xEF\xBB\xBF" + std::string(text);
}

}
