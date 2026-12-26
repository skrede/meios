#ifndef HPP_GUARD_MEIOS_MODEL_DETAIL_NARROW_TEXT_H
#define HPP_GUARD_MEIOS_MODEL_DETAIL_NARROW_TEXT_H

#include <string>
#include <cstdint>
#include <filesystem>
#include <system_error>

namespace meios::detail
{

inline std::string ascii_text(const std::filesystem::path &path)
{
    std::string text;
    for(const std::filesystem::path::value_type unit : path.native())
        text += static_cast<std::uint32_t>(unit) < 0x80 ? static_cast<char>(unit) : '?';
    return text;
}

inline std::string utf8_text(const std::filesystem::path &path)
try
{
    const std::u8string text = path.u8string();
    return {reinterpret_cast<const char *>(text.data()), text.size()};
}
catch(const std::system_error &)
{
    return ascii_text(path);
}

// The path as string() spells it. MSVC's string() throws for a name the active code page cannot spell; the UTF-8
// spelling then stands in, and for an unpaired surrogate, which has none, a question mark.
inline std::string narrow_text(const std::filesystem::path &path)
try
{
    return path.string();
}
catch(const std::system_error &)
{
    return utf8_text(path);
}

}

#endif
