#ifndef HPP_GUARD_MEIOS_CLI_JSON_ESCAPE_H
#define HPP_GUARD_MEIOS_CLI_JSON_ESCAPE_H

#include <string>
#include <cstdio>

namespace meios::cli
{

// RFC 8259 section 7 forbids a raw control byte in a string, so every C0 byte is escaped along with the quote
// and the backslash.
inline std::string json_escape(const std::string &text)
{
    std::string out;
    for(const char raw : text)
    {
        const unsigned char byte = static_cast<unsigned char>(raw);
        if(raw == '"' || raw == '\\')
            out += { '\\', raw };
        else if(byte < 0x20)
        {
            char buffer[8];
            std::snprintf(buffer, sizeof(buffer), "\\u%04x", byte);
            out += buffer;
        }
        else
            out += raw;
    }
    return out;
}

}

#endif
