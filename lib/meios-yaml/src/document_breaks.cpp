#include "document_breaks.h"

#include <span>
#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace meios::detail
{
namespace
{

std::size_t break_length(std::string_view text, std::size_t at)
{
    if(text.substr(at, 2) == "\xC2\x85")
        return 2;
    const std::string_view three = text.substr(at, 3);
    return three == "\xE2\x80\xA8" || three == "\xE2\x80\xA9" ? 3 : 0;
}

void line_feed_after_returns(std::string &out)
{
    for(auto back = out.rbegin(); back != out.rend() && *back == '\r'; ++back)
        *back = '\n';
    out.push_back('\n');
}

}

// Next line, line separator and paragraph separator are line breaks in YAML 1.1 (section 5.4) but not in the
// YAML 1.2 the parser reads, so each is handed over as a line feed; a carriage return before one is a break of
// its own and must not pair with that line feed. A separator's place is kept: a fold keeps it where a line feed
// would fold to a space.
breaks_read line_breaks_read(std::string_view text)
{
    breaks_read read{};
    for(std::size_t at = 0; at < text.size();)
    {
        const std::size_t length = break_length(text, at);
        if(length == 0)
        {
            read.text.push_back(text[at++]);
            continue;
        }
        if(length == 3)
            read.separators.push_back(separator{read.text.size(), static_cast<std::uint8_t>(text[at + 2]) == 0xA8u ? 0x2028u : 0x2029u});
        line_feed_after_returns(read.text);
        at += length;
    }
    return read;
}

// A carriage return and line feed pair is one break; a separator the answered text holds as a line feed is spelled
// again as itself.
std::string break_spelled(std::string_view text, std::size_t &at, std::span<const separator> &ahead)
{
    while(!ahead.empty() && ahead.front().at < at)
        ahead = ahead.subspan(1);
    const bool kept = !ahead.empty() && ahead.front().at == at;
    at += text.substr(at, 2) == "\r\n" ? 2u : 1u;
    if(!kept)
        return "\n";
    return {'\xE2', '\x80', static_cast<char>(0x80u | (ahead.front().point & 0x3Fu))};
}

}
