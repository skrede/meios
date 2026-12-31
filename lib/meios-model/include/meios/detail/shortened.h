#ifndef HPP_GUARD_MEIOS_MODEL_DETAIL_SHORTENED_H
#define HPP_GUARD_MEIOS_MODEL_DETAIL_SHORTENED_H

#include <string>
#include <cstddef>
#include <string_view>

namespace meios::detail
{

// The nearest place at or before this one that parts no UTF-8 character. A text in another encoding is parted anywhere.
inline std::size_t character_start(std::string_view text, std::size_t at)
{
    for(std::size_t back = 0; back < 4 && back <= at; ++back)
        if(at - back == text.size() || (static_cast<unsigned char>(text[at - back]) & 0xC0U) != 0x80U)
            return at - back;
    return at;
}

// Two thirds of what is kept come from the beginning.
inline std::string without_middle(std::string_view text, std::size_t kept)
{
    if(text.size() <= kept)
        return std::string(text);
    const std::size_t head = character_start(text, kept - kept / 3);
    const std::size_t tail = character_start(text, text.size() - kept / 3);
    return std::string(text.substr(0, head)) + "[... " + std::to_string(tail - head) + " bytes left out ...]" + std::string(text.substr(tail));
}

// A message of more than 1,000 bytes keeps 180 of each text between single quotes, and 8,000 as a whole. Many messages may name
// the same thing, so a long name would make them grow with the square of the document.
inline std::string shortened(std::string_view message)
{
    if(message.size() <= 1000)
        return std::string(message);
    std::string out;
    while(!message.empty())
    {
        const std::size_t open  = message.find('\'');
        const std::size_t close = open == std::string_view::npos ? open : message.find('\'', open + 1);
        if(close == std::string_view::npos)
            break;
        out.append(message.substr(0, open + 1)).append(without_middle(message.substr(open + 1, close - open - 1), 180)) += '\'';
        message.remove_prefix(close + 1);
    }
    return without_middle(out.append(message), 8000);
}

}

#endif
