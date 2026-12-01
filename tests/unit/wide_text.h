#ifndef HPP_GUARD_MEIOS_UNIT_WIDE_TEXT_H
#define HPP_GUARD_MEIOS_UNIT_WIDE_TEXT_H

#include <string>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace wide_text
{

struct encoding
{
    std::size_t width;
    bool little;
    bool marked;
};

constexpr encoding utf16le{2, true, true};
constexpr encoding utf16be{2, false, true};
constexpr encoding utf32le{4, true, true};
constexpr encoding utf32be{4, false, true};
constexpr encoding utf16le_unmarked{2, true, false};
constexpr encoding utf16be_unmarked{2, false, false};
constexpr encoding utf32le_unmarked{4, true, false};
constexpr encoding utf32be_unmarked{4, false, false};

inline void put(std::string &out, std::uint32_t unit, const encoding &as)
{
    for(std::size_t at = 0; at < as.width; ++at)
    {
        const std::size_t shift = 8 * (as.little ? at : as.width - 1 - at);
        out += static_cast<char>((unit >> shift) & 0xFFu);
    }
}

// A code point past the basic plane is spelled in UTF-16 as a surrogate pair (RFC 2781).
inline std::string encoded(std::u32string_view text, const encoding &as)
{
    std::string out;
    if(as.marked)
        put(out, 0xFEFFu, as);
    for(const char32_t one : text)
    {
        const std::uint32_t point = static_cast<std::uint32_t>(one);
        if(as.width == 4 || point < 0x10000u)
        {
            put(out, point, as);
            continue;
        }
        put(out, 0xD800u + ((point - 0x10000u) >> 10), as);
        put(out, 0xDC00u + ((point - 0x10000u) & 0x3FFu), as);
    }
    return out;
}

}

#endif
