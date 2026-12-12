#include "glob_syntax.h"

#include <cstdint>

namespace meios::detail
{

// PEP 383: Python reads a byte that does not decode as the lone surrogate U+DC80-U+DCFF, so such a byte
// is matched as one character of its own.
utf8_point glob_point(std::string_view text, std::size_t at)
{
    const utf8_point point = decode_utf8(text, at);
    if(point.value != malformed_utf8)
        return point;
    return utf8_point{char32_t{0xDC00} + static_cast<std::uint8_t>(text[at]), 1};
}

// Python's fnmatch.translate: a `!` first negates, a `]` first (after any `!`) is a member, and the class
// runs to the next `]`; without one the `[` is literal.
std::optional<glob_class> read_glob_class(std::string_view pattern, std::size_t open)
{
    const bool negated      = open < pattern.size() && pattern[open] == '!';
    const std::size_t first = open + (negated ? 1 : 0);
    const std::size_t close = pattern.find(']', first < pattern.size() && pattern[first] == ']' ? first + 1 : first);
    if(close == std::string_view::npos)
        return std::nullopt;
    return glob_class{pattern.substr(first, close - first), close + 1, negated};
}

// A `-` between two members spans them, a reversed span holding nothing; a `-` first or last is a member.
glob_span next_glob_span(std::string_view members, std::size_t &at)
{
    const utf8_point low = glob_point(members, at);
    at += low.length;
    if(at + 1 >= members.size() || members[at] != '-')
        return glob_span{low.value, low.value};
    const utf8_point high = glob_point(members, at + 1);
    at += 1 + high.length;
    return glob_span{low.value, high.value};
}

}
