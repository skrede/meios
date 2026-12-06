#include "block_refold.h"
#include "scalar_refold.h"
#include "document_breaks.h"

#include <span>
#include <string>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <algorithm>
#include <string_view>

namespace meios::detail
{
namespace
{

struct walk
{
    std::string_view source;
    std::span<const separator> separators;
    std::string_view value;
    std::size_t at;
    std::size_t taken;
    std::string out;
};

bool is_blank(std::string_view source, std::size_t at)
{
    return at < source.size() && (source[at] == ' ' || source[at] == '\t');
}

bool is_break(std::string_view source, std::size_t at)
{
    return at < source.size() && (source[at] == '\n' || source[at] == '\r');
}

std::size_t past_blanks(std::string_view source, std::size_t at)
{
    while(is_blank(source, at))
        ++at;
    return at;
}

// Anchors and tags lead the scalar's mark; a comment or a line break may part them from its first character.
std::size_t past_properties(std::string_view source, std::size_t at)
{
    while(at < source.size() && (source[at] == '&' || source[at] == '!'))
    {
        while(at < source.size() && !is_blank(source, at) && !is_break(source, at))
            ++at;
        while(is_blank(source, at) || is_break(source, at) || (at < source.size() && source[at] == '#'))
            at = source[at] == '#' ? std::min(source.find_first_of("\r\n", at), source.size()) : at + 1;
    }
    return at;
}

// The parser folds a run of n breaks as YAML 1.2 does: a lone break to a space, otherwise a line feed for each
// break after the first, and an escaped first break to nothing. YAML 1.1 keeps a first break that is a separator,
// and every later break as itself.
bool run_refolded(walk &w, bool escaped)
{
    const std::string first = break_spelled(w.source, w.at, w.separators);
    std::string later;
    std::size_t count = 1;
    for(w.at = past_blanks(w.source, w.at); is_break(w.source, w.at); w.at = past_blanks(w.source, w.at), ++count)
        later += break_spelled(w.source, w.at, w.separators);
    const std::string written = !escaped && count == 1 ? " " : std::string(count - 1, '\n');
    if(w.value.substr(w.taken, written.size()) != written)
        return false;
    w.taken += written.size();
    if(!escaped)
        w.out += first != "\n" ? first : std::string(count == 1 ? " " : "");
    w.out += later;
    return true;
}

std::size_t point_length(std::uint8_t lead)
{
    return lead < 0x80u ? 1u : lead < 0xC0u ? 0u : lead < 0xE0u ? 2u : lead < 0xF0u ? 3u : 4u;
}

// An escape stands for one character of the value however it is spelled.
bool escape_taken(walk &w)
{
    if(++w.at >= w.source.size())
        return false;
    if(is_break(w.source, w.at))
        return run_refolded(w, true);
    const char kind = w.source[w.at];
    w.at += kind == 'x' ? 3u : kind == 'u' ? 5u : kind == 'U' ? 9u : 1u;
    const std::size_t length = point_length(static_cast<std::uint8_t>(w.value[w.taken]));
    if(length == 0 || w.taken + length > w.value.size())
        return false;
    w.out += w.value.substr(w.taken, length);
    w.taken += length;
    return true;
}

bool blanks_taken(walk &w)
{
    const std::size_t past = past_blanks(w.source, w.at);
    if(is_break(w.source, past))
    {
        w.at = past;
        return run_refolded(w, false);
    }
    const std::string_view blanks = w.source.substr(w.at, past - w.at);
    if(w.value.substr(w.taken, blanks.size()) != blanks)
        return false;
    w.out += blanks;
    w.taken += blanks.size();
    w.at = past;
    return true;
}

bool character_taken(walk &w, std::size_t spelled)
{
    if(w.value[w.taken] != w.source[w.at])
        return false;
    w.out += w.source[w.at];
    w.at += spelled;
    ++w.taken;
    return true;
}

bool step(walk &w, char style)
{
    if(w.at >= w.source.size())
        return false;
    const char one = w.source[w.at];
    if(is_blank(w.source, w.at) || is_break(w.source, w.at))
        return blanks_taken(w);
    if(style == '"' && one == '\\')
        return escape_taken(w);
    const bool doubled = style == '\'' && one == '\'' && w.source.substr(w.at, 2) == "''";
    if(one == style && !doubled)
        return false;
    return character_taken(w, doubled ? 2u : 1u);
}

}

// The parser reads every break as a line feed. A fold at a separator keeps the separator where a line feed
// would give a space, so a scalar reaching one is read again from its source, its characters taken from the
// parser's value and only its folds written anew.
std::string refolded(std::string value, std::string_view source, std::span<const separator> separators, std::size_t from)
{
    const auto next = std::ranges::lower_bound(separators, from, {}, &separator::at);
    if(next == separators.end())
        return value;
    const std::size_t start = past_properties(source, from);
    if(start >= source.size())
        return value;
    if(source[start] == '|' || source[start] == '>')
        return block_refolded(value, source, std::span(next, separators.end()), start).value_or(std::move(value));
    const char style = source[start] == '"' || source[start] == '\'' ? source[start] : ' ';
    walk w{source, std::span(next, separators.end()), value, style == ' ' ? start : start + 1, 0, {}};
    while(w.taken < w.value.size())
        if(!step(w, style))
            return value;
    return std::move(w.out);
}

}
