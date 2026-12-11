#include "lexer.h"
#include "lexer_string.h"

#include "meios/xacro/value.h"

#include <string>
#include <vector>
#include <cstddef>
#include <algorithm>
#include <string_view>

namespace meios::detail
{

bool line_break(char c)
{
    return c == '\n' || c == '\r';
}

// The core reads no escape sequence, so a backslash in either quote style refuses as unsupported, left to eval-python,
// which reads escapes. A raw line break leaves the literal unterminated, as in Python, and its token stops before the
// break so the message holds no more of the expression. A refusal consumes the rest: nothing resynchronizes.
std::size_t push_string(std::string_view src, std::size_t i, std::vector<token> &out)
{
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
    const std::size_t close = src.find(src[quote], quote + 1);
    const std::size_t end   = close == std::string_view::npos ? src.size() : close + 1;
    out.push_back(token{ token_kind::error, src.substr(i, end - i) });
    return end;
}

// Python ends a comment at either line break, a lone CR included.
std::size_t skip_comment(std::string_view src, std::size_t i)
{
    return std::min(src.find_first_of("\n\r", i), src.size());
}

}
