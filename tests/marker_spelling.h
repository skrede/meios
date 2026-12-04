#ifndef HPP_GUARD_MEIOS_TESTS_MARKER_SPELLING_H
#define HPP_GUARD_MEIOS_TESTS_MARKER_SPELLING_H

#include <meios/xacro/container_marker.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <string_view>

namespace marker
{

// pugixml writes a control character as a two-digit decimal reference, never as its byte (text_output_escaped),
// so a marker surviving a strip reads "&#01;" in a serialized document.
inline std::string as_written(char one)
{
    const int code = static_cast<int>(one);
    return std::string{ "&#" } + static_cast<char>('0' + code / 10)
        + static_cast<char>('0' + code % 10) + ';';
}

// The hexadecimal spelling an author writes, which the XML parser resolves to the byte itself
// before any of this code sees the text.
inline std::string as_referenced(char one)
{
    constexpr std::string_view digits = "0123456789abcdef";
    const unsigned code = static_cast<unsigned char>(one);
    return std::string{ "&#x" } + digits[code >> 4] + digits[code & 0xFu] + ';';
}

// Reports on the output strip alone, and only where a case emits a marker-bearing value whole; a scalar derived
// from one cannot make it fail.
inline void absent_from(const std::string &document)
{
    for(char one : meios::detail::container_markers)
    {
        INFO("marker byte " << static_cast<int>(one));
        CHECK(document.find(one) == std::string::npos);
        CHECK(document.find(as_written(one)) == std::string::npos);
    }
}

inline bool forged_in(const std::string &authored)
{
    for(char one : meios::detail::container_markers)
    {
        if(authored.find(one) != std::string::npos
           || authored.find(as_referenced(one)) != std::string::npos)
            return true;
    }
    return false;
}

}

#endif
