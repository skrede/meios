#ifndef HPP_GUARD_MEIOS_MODEL_DETAIL_WIDE_TEXT_H
#define HPP_GUARD_MEIOS_MODEL_DETAIL_WIDE_TEXT_H

#include "meios/detail/utf8.h"

#include <string>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace meios::detail
{

// The bytes of one unit, their order, and how many bytes stand before the text. Bytes are no wide text if a unit is one byte.
struct text_layout
{
    std::size_t width;
    bool little;
    std::size_t skip;
};

inline char32_t unit_at(std::string_view bytes, std::size_t at, const text_layout &as)
{
    char32_t unit = 0;
    for(std::size_t one = 0; one < as.width; ++one)
        unit = (unit << 8) | static_cast<std::uint8_t>(bytes[as.little ? at + as.width - 1 - one : at + one]);
    return unit;
}

// The character at a place in UTF-16 or UTF-32 and its length in bytes. An unpaired surrogate and a UTF-32 unit outside the
// code space are U+FFFD: UTF-8 cannot carry a surrogate (RFC 3629), and U+FFFD stands for each ill-formed unit as the Unicode
// Standard's substitution practice (chapter 3) has it.
inline utf8_point decode_wide(std::string_view bytes, std::size_t at, const text_layout &as)
{
    constexpr char32_t replacement = 0xFFFD;
    const char32_t unit            = unit_at(bytes, at, as);
    if(unit < 0xD800 || (unit >= 0xE000 && unit <= 0x10FFFF))
        return utf8_point{unit, as.width};
    if(as.width == 2 && unit < 0xDC00 && at + 4 <= bytes.size())
        if(const char32_t next = unit_at(bytes, at + 2, as); next >= 0xDC00 && next < 0xE000)
            return utf8_point{0x10000 + ((unit & 0x3FF) << 10) + (next & 0x3FF), 4};
    return utf8_point{replacement, as.width};
}

// A last unit that is cut short is left out.
inline std::string utf8_of(std::string_view bytes, const text_layout &as)
{
    std::string out;
    for(std::size_t at = as.skip; at + as.width <= bytes.size();)
    {
        const utf8_point one = decode_wide(bytes, at, as);
        append_utf8(out, one.value);
        at += one.length;
    }
    return out;
}

}

#endif
