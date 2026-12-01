#include "document_utf8.h"

#include <string>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace meios::detail
{
namespace
{

constexpr std::string_view replacement = "\xEF\xBF\xBD";

struct lead_byte
{
    std::size_t extra;
    std::uint8_t low;
    std::uint8_t high;
};

// The Unicode Standard, chapter 3, Table 3-7: how many continuation bytes a lead takes, and the range its
// first continuation byte must lie in; a byte that leads nothing takes none.
lead_byte lead_of(std::uint8_t byte)
{
    if(byte >= 0xC2u && byte <= 0xDFu)
        return lead_byte{1, 0x80u, 0xBFu};
    if(byte == 0xE0u)
        return lead_byte{2, 0xA0u, 0xBFu};
    if(byte == 0xEDu)
        return lead_byte{2, 0x80u, 0x9Fu};
    if(byte >= 0xE1u && byte <= 0xEFu)
        return lead_byte{2, 0x80u, 0xBFu};
    if(byte == 0xF0u)
        return lead_byte{3, 0x90u, 0xBFu};
    if(byte >= 0xF1u && byte <= 0xF3u)
        return lead_byte{3, 0x80u, 0xBFu};
    if(byte == 0xF4u)
        return lead_byte{3, 0x80u, 0x8Fu};
    return lead_byte{0, 0x00u, 0x00u};
}

std::size_t taken_from(std::string_view bytes, std::size_t at, const lead_byte &lead)
{
    std::size_t taken = 1;
    while(taken <= lead.extra && at + taken < bytes.size())
    {
        const std::uint8_t one  = static_cast<std::uint8_t>(bytes[at + taken]);
        const std::uint8_t low  = taken == 1 ? lead.low : 0x80u;
        const std::uint8_t high = taken == 1 ? lead.high : 0xBFu;
        if(one < low || one > high)
            break;
        ++taken;
    }
    return taken;
}

}

// Each maximal subpart of an ill-formed sequence becomes one U+FFFD, the substitution practice of the
// Unicode Standard, chapter 3 ("U+FFFD Substitution of Maximal Subparts").
std::string well_formed_utf8(std::string_view bytes)
{
    std::string out;
    out.reserve(bytes.size());
    std::size_t at = 0;
    while(at < bytes.size())
    {
        const std::uint8_t byte = static_cast<std::uint8_t>(bytes[at]);
        if(byte < 0x80u)
        {
            out.push_back(bytes[at++]);
            continue;
        }
        const lead_byte lead    = lead_of(byte);
        const std::size_t taken = taken_from(bytes, at, lead);
        if(lead.extra > 0 && taken == lead.extra + 1)
            out.append(bytes.substr(at, taken));
        else
            out.append(replacement);
        at += taken;
    }
    return out;
}

}
