#include "document_utf8.h"
#include "document_encoding.h"

#include "meios/detail/wide_text.h"

#include <string>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace meios::detail
{
namespace
{

bool byte_is(std::string_view bytes, std::size_t at, std::uint8_t want)
{
    return at < bytes.size() && static_cast<std::uint8_t>(bytes[at]) == want;
}

bool plain(std::string_view bytes, std::size_t at)
{
    if(at >= bytes.size())
        return false;
    const std::uint8_t one = static_cast<std::uint8_t>(bytes[at]);
    return one != 0x00 && one != 0xBB && one != 0xBF && one != 0xEF && one != 0xFE && one != 0xFF;
}

// A key-led text opens with two characters below U+0100, so the zero bytes that suggest a wide encoding
// recur in the second unit of a genuine one; without them the text is UTF-8 and its zero byte is content.
text_layout inferred(std::string_view bytes, const text_layout &as)
{
    if(2 * as.width > bytes.size() || unit_at(bytes, as.width, as) < 0x100u)
        return as;
    return text_layout{1, false, 0};
}

// The encoding is decided as yaml-cpp's stream intro decides it: by a byte-order mark, or by where
// zero bytes fall among the first four.
text_layout detected(std::string_view bytes)
{
    if(bytes.starts_with(std::string_view("\0\0\xFE\xFF", 4)))
        return text_layout{4, false, 4};
    if(bytes.starts_with(std::string_view("\0\0\0", 3)))
        return inferred(bytes, text_layout{4, false, 0});
    if(byte_is(bytes, 0, 0x00) && plain(bytes, 1))
        return inferred(bytes, text_layout{2, false, 0});
    if(bytes.starts_with("\xFE\xFF"))
        return text_layout{2, false, 2};
    if(bytes.starts_with(std::string_view("\xFF\xFE\0\0", 4)))
        return text_layout{4, true, 4};
    if(bytes.starts_with("\xFF\xFE"))
        return text_layout{2, true, 2};
    if(plain(bytes, 0) && byte_is(bytes, 1, 0x00))
        return inferred(bytes, text_layout{byte_is(bytes, 2, 0x00) && byte_is(bytes, 3, 0x00) ? 4u : 2u, true, 0});
    return text_layout{1, false, bytes.starts_with("\xEF\xBB\xBF") ? 3u : 0u};
}

}

std::string utf8_text(std::string_view bytes)
{
    const text_layout as = detected(bytes);
    if(as.width == 1)
        return well_formed_utf8(bytes.substr(as.skip));
    // A last unit that is cut short is one ill-formed unit more.
    return utf8_of(bytes, as) + ((bytes.size() - as.skip) % as.width == 0 ? "" : "\xEF\xBF\xBD");
}

// The parser drops one leading mark and counts positions after it, so behind exactly one mark every position
// indexes the text the builder checks, and a second mark or a zero byte reads as content.
std::string parser_input(std::string_view text)
{
    return "\xEF\xBB\xBF" + std::string(text);
}

}
