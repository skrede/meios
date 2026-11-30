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

// The parser reserves the end-of-input character and stands U+FFFD in its place, and a UTF-32 unit
// past U+1FFFFF keeps only the bits a four-byte sequence holds, as the parser's own encoder keeps them.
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

// The parser's conversion, followed as it runs: a high surrogate with no low one after it becomes
// U+FFFD, and when the unit after it is no surrogate at all the high surrogate itself is kept in
// that unit's place.
std::size_t after_high(std::string &out, std::string_view bytes, std::size_t at, const layout &as, std::uint32_t high)
{
    for(; at + 2 <= bytes.size(); at += 2)
    {
        const std::uint32_t next = unit_at(bytes, at, as);
        append(out, is_low(next) ? 0x10000u + ((high & 0x3FFu) << 10) + (next & 0x3FFu) : replacement);
        if(!is_high(next))
        {
            if(!is_low(next))
                append(out, high);
            return at + 2;
        }
        high = next;
    }
    append(out, replacement);
    return bytes.size();
}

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
            append(out, as.width == 2 && is_low(unit) ? replacement : unit);
    }
    return out;
}

}

document_text utf8_text(std::string_view bytes)
{
    const layout as = detected(bytes);
    if(as.width == 1)
        return document_text{std::string(bytes.substr(as.skip)), false};
    return document_text{transcoded(bytes, as), true};
}

// The parser judges the encoding again from the first bytes it is handed. A transcoded text goes
// behind a UTF-8 mark so it is read as it stands, as does a text opening on a zero byte, which the
// parser could otherwise take for UTF-16 or UTF-32.
std::string parser_input(const document_text &text)
{
    if(!text.transcoded && !text.utf8.starts_with('\0'))
        return text.utf8;
    return "\xEF\xBB\xBF" + text.utf8;
}

}
