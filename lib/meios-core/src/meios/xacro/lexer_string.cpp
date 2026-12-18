#include "lexer.h"
#include "lexer_string.h"

#include "meios/xacro/value.h"

#include <string>
#include <vector>
#include <cstddef>
#include <optional>
#include <algorithm>
#include <string_view>

namespace meios::detail
{

bool line_break(char c)
{
    return c == '\n' || c == '\r';
}

bool raw_literal(std::string_view text)
{
    return text.size() >= 2 && (text[0] == 'r' || text[0] == 'R') && (text[1] == '\'' || text[1] == '"');
}

bool triple_quoted(std::string_view text)
{
    return text.size() >= 3 && (text[0] == '\'' || text[0] == '"') && text[1] == text[0] && text[2] == text[0];
}

namespace
{

// A backslash keeps the character after it from closing the literal, in a raw literal too.
std::size_t literal_end(std::string_view src, std::size_t j, std::string_view close, bool spans_lines)
{
    while(j < src.size() && src.substr(j, close.size()) != close && (spans_lines || !line_break(src[j])))
        j += src[j] == '\\' ? std::size_t{ 2 } : std::size_t{ 1 };
    return std::min(j, src.size());
}

}

std::optional<std::size_t> closed_literal_end(std::string_view src, std::size_t i)
{
    const std::size_t open = raw_literal(src.substr(i, 2)) ? i + 1 : i;
    if(open >= src.size() || (src[open] != '\'' && src[open] != '"')) return std::nullopt;
    const std::size_t width      = triple_quoted(src.substr(open, 3)) ? 3 : 1;
    const std::string_view close = src.substr(open, width);
    const std::size_t j          = literal_end(src, open + width, close, width == 3);
    if(src.substr(j, width) != close) return std::nullopt;
    return j + width;
}

// Python reads the raw and the triple-quoted literal and the core does not: a closed one refuses as unsupported, an
// unclosed one as the unterminated literal Python also refuses. Either consumes the rest, as any refusal does.
std::size_t push_unread_literal(std::string_view src, std::size_t i, std::size_t open, std::vector<token> &out)
{
    const std::size_t width      = triple_quoted(src.substr(open, 3)) ? 3 : 1;
    const std::string_view close = src.substr(open, width);
    const std::size_t j          = literal_end(src, open + width, close, width == 3);
    if(src.substr(j, width) == close)
        out.push_back(token{ token_kind::unsupported, src.substr(i, j + width - i) });
    else
        out.push_back(token{ token_kind::error, src.substr(i, j - i) });
    return src.size();
}

// The core reads no escape sequence, so a backslash in either quote style refuses as unsupported, left to eval-python,
// which reads escapes. A raw line break leaves the literal unterminated, as in Python, and its token stops before the
// break so the message holds no more of the expression. A refusal consumes the rest of the source.
std::size_t push_string(std::string_view src, std::size_t i, std::vector<token> &out)
{
    if(triple_quoted(src.substr(i, 3))) return push_unread_literal(src, i, i, out);
    const char quote = src[i];
    std::size_t j    = i + 1;
    while(j < src.size() && src[j] != quote && src[j] != '\\' && !line_break(src[j])) ++j;
    if(j == src.size() || src[j] != quote)
    {
        const bool unsupported = j != src.size() && src[j] == '\\';
        out.push_back(token{ unsupported ? token_kind::unsupported : token_kind::error,
                             unsupported ? src.substr(i) : src.substr(i, j - i) });
        return src.size();
    }
    out.push_back(token{ token_kind::string, src.substr(i, j - i + 1),
                         value{ std::string(src.substr(i + 1, j - i - 1)) } });
    return j + 1;
}

std::size_t push_bytes(std::string_view src, std::size_t i, std::size_t quote, std::vector<token> &out)
{
    // Unlike Python, a raw line break does not end the literal, so a fault after its closing quote is still read.
    const std::size_t close = literal_end(src, quote + 1, src.substr(quote, 1), true);
    const std::size_t end   = close < src.size() ? close + 1 : src.size();
    out.push_back(token{ token_kind::error, src.substr(i, end - i) });
    return end;
}

// Python ends a comment at either line break, a lone CR included.
std::size_t skip_comment(std::string_view src, std::size_t i)
{
    return std::min(src.find_first_of("\n\r", i), src.size());
}

}
