#ifndef HPP_GUARD_MEIOS_UNIT_NATIVE_YAML_CHARACTER_H
#define HPP_GUARD_MEIOS_UNIT_NATIVE_YAML_CHARACTER_H

#include "wide_text.h"
#include "document_probe.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <cstdint>
#include <string_view>

#ifdef MEIOS_TEST_HAS_YAML

namespace yaml_character
{

inline std::string code_of(std::uint32_t point)
{
    constexpr std::string_view digits = "0123456789ABCDEF";
    std::string code                  = "U+";
    for(std::int32_t shift = 12; shift >= 0; shift -= 4)
        code += digits[(point >> shift) & 0xFu];
    return code;
}

inline std::string utf8_of(std::uint32_t point)
{
    if(point < 0x80u)
        return std::string(1, static_cast<char>(point));
    if(point < 0x800u)
        return {static_cast<char>(0xC0u | (point >> 6)), static_cast<char>(0x80u | (point & 0x3Fu))};
    return {static_cast<char>(0xE0u | (point >> 12)), static_cast<char>(0x80u | ((point >> 6) & 0x3Fu)), static_cast<char>(0x80u | (point & 0x3Fu))};
}

inline std::string spelled_in_utf8(std::u32string_view text)
{
    std::string spelling;
    for(const char32_t one : text)
        spelling += utf8_of(static_cast<std::uint32_t>(one));
    return spelling;
}

inline std::u32string holding(std::u32string_view before, std::uint32_t point, std::u32string_view after)
{
    std::u32string text(before);
    text += static_cast<char32_t>(point);
    return text += after;
}

inline bool holds(const std::string &message, std::string_view part)
{
    UNSCOPED_INFO("message [" << message << "], looking for [" << part << "]");
    return message.find(part) != std::string::npos;
}

inline std::string message_of(std::string_view document)
{
    const document_probe::outcome out = document_probe::read(document);
    return out.messages.empty() ? std::string() : out.messages.front();
}

inline bool refuses_naming(std::string_view document, std::uint32_t point, std::string_view where)
{
    const document_probe::outcome out = document_probe::read(document);
    if(out.parsed || out.failure != meios::yaml_failure::refused || out.messages.size() != 1)
        return false;
    const std::string &message = out.messages.front();
    return holds(message, "the auxiliary document does not parse") && holds(message, code_of(point)) && holds(message, "line " + std::string(where));
}

inline bool reads_alike(std::u32string_view text, std::string_view spelling, const wide_text::encoding &as)
{
    const document_probe::outcome spelled = document_probe::read(spelling);
    const document_probe::outcome out     = document_probe::read(wide_text::encoded(text, as));
    return spelled.parsed.has_value() && out.parsed.has_value() && *out.parsed == *spelled.parsed;
}

}

#endif

#endif
