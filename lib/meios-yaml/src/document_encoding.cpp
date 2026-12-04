#include "document_utf8.h"
#include "document_encoding.h"

#include <string>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace meios::detail
{
namespace
{

constexpr std::uint32_t replacement = 0xFFFDu;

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

std::uint32_t unit_at(std::string_view bytes, std::size_t at, const layout &as)
{
    std::uint32_t unit = 0;
    for(std::size_t one = 0; one < as.width; ++one)
        unit = (unit << 8) | static_cast<std::uint8_t>(bytes[as.little ? at + as.width - 1 - one : at + one]);
    return unit;
}

// A key-led text opens with two characters below U+0100, so the zero bytes that suggest a wide encoding
// recur in the second unit of a genuine one; without them the text is UTF-8 and its zero byte is content.
layout inferred(std::string_view bytes, const layout &as)
{
    if(2 * as.width > bytes.size() || unit_at(bytes, as.width, as) < 0x100u)
        return as;
    return layout{1, false, 0};
}

// The encoding is decided as yaml-cpp's stream intro decides it: by a byte-order mark, or by where
// zero bytes fall among the first four.
layout detected(std::string_view bytes)
{
    if(bytes.starts_with(std::string_view("\0\0\xFE\xFF", 4)))
        return layout{4, false, 4};
    if(bytes.starts_with(std::string_view("\0\0\0", 3)))
        return inferred(bytes, layout{4, false, 0});
    if(byte_is(bytes, 0, 0x00) && plain(bytes, 1))
        return inferred(bytes, layout{2, false, 0});
    if(bytes.starts_with("\xFE\xFF"))
        return layout{2, false, 2};
    if(bytes.starts_with(std::string_view("\xFF\xFE\0\0", 4)))
        return layout{4, true, 4};
    if(bytes.starts_with("\xFF\xFE"))
        return layout{2, true, 2};
    if(plain(bytes, 0) && byte_is(bytes, 1, 0x00))
        return inferred(bytes, layout{byte_is(bytes, 2, 0x00) && byte_is(bytes, 3, 0x00) ? 4u : 2u, true, 0});
    return layout{1, false, bytes.starts_with("\xEF\xBB\xBF") ? 3u : 0u};
}

void append(std::string &out, std::uint32_t point)
{
    constexpr std::uint8_t lead[]      = {0x00, 0xC0, 0xE0, 0xF0};
    constexpr std::uint8_t lead_bits[] = {0x7F, 0x1F, 0x0F, 0x07};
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

// An unpaired surrogate, a UTF-32 unit outside the code space or a final unit cut short becomes U+FFFD and the unit after it is decoded as
// itself: UTF-8 cannot carry a surrogate (RFC 3629), and U+FFFD stands for each ill-formed unit as the Unicode Standard's substitution practice (chapter 3) has it.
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
    if(at < bytes.size())
        append(out, replacement);
    return out;
}

}

std::string utf8_text(std::string_view bytes)
{
    const layout as = detected(bytes);
    if(as.width == 1)
        return well_formed_utf8(bytes.substr(as.skip));
    return transcoded(bytes, as);
}

// The parser drops one leading mark and counts positions after it, so a text handed behind exactly
// one mark keeps every position an index into the text the builder checks, and a second mark or a
// zero byte is read as the text's content rather than judged as an encoding again.
std::string parser_input(std::string_view text)
{
    return "\xEF\xBB\xBF" + std::string(text);
}

// Next line is a line break in YAML 1.1 (section 5.4) but not in the YAML 1.2 the parser reads, so it is handed over
// as a line feed; a carriage return before it is a break of its own and must not pair with that line feed.
std::string line_breaks_read(std::string_view text)
{
    std::string out;
    for(std::size_t at = 0; at < text.size(); ++at)
    {
        if(text.substr(at, 2) != "\xC2\x85")
        {
            out.push_back(text[at]);
            continue;
        }
        for(auto back = out.rbegin(); back != out.rend() && *back == '\r'; ++back)
            *back = '\n';
        out.push_back('\n');
        ++at;
    }
    return out;
}

}
