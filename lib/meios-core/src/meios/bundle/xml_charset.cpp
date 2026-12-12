#include "writer_detail.h"

#include "meios/detail/utf8.h"

#include <pugixml.hpp>

#include <string>
#include <cstddef>
#include <string_view>

namespace meios::detail
{

namespace
{

int sequence_length(unsigned char lead)
{
    if(lead < 0x80)
        return 1;
    if((lead >> 5) == 0x6)
        return 2;
    if((lead >> 4) == 0xE)
        return 3;
    if((lead >> 3) == 0x1E)
        return 4;
    return 0;
}

bool decode(std::string_view text, std::size_t &i, char32_t &cp)
{
    const unsigned char lead = static_cast<unsigned char>(text[i]);
    const int length = sequence_length(lead);
    if(length == 0 || i + static_cast<std::size_t>(length) > text.size())
        return false;
    static const char32_t lead_mask[5] = { 0, 0x7F, 0x1F, 0x0F, 0x07 };
    cp = lead & lead_mask[length];
    for(int k = 1; k < length; ++k)
    {
        const unsigned char byte = static_cast<unsigned char>(text[i + static_cast<std::size_t>(k)]);
        if((byte >> 6) != 0x2)
            return false;
        cp = (cp << 6) | (byte & 0x3F);
    }
    static const char32_t lead_min[5] = { 0, 0, 0x80, 0x800, 0x10000 };
    if(cp < lead_min[length])
        return false;
    i += static_cast<std::size_t>(length);
    return true;
}

}

bool xml10_char_ok(std::string_view text)
{
    std::size_t i = 0;
    while(i < text.size())
    {
        char32_t cp = 0;
        if(!decode(text, i, cp) || !xml_char(cp))
            return false;
    }
    return true;
}

// pugixml keeps a value as a C string, so a NUL would end it silently; the overlong pair keeps it visible to the
// charset check, which refuses before anything is written.
void set_record_text(pugi::xml_attribute attribute, std::string_view text)
{
    std::string stored(text);
    for(std::size_t at = stored.find('\0'); at != std::string::npos; at = stored.find('\0', at + 2))
        stored.replace(at, 1, "\xC0\x80");
    attribute.set_value(stored.c_str());
}

}
