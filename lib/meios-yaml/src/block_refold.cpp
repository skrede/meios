#include "block_refold.h"
#include "document_breaks.h"

#include <span>
#include <string>
#include <cstddef>
#include <utility>
#include <optional>
#include <algorithm>
#include <string_view>

namespace meios::detail
{
namespace
{

struct line_breaks
{
    std::string first;
    std::string later;
    std::size_t count;
};

struct block_walk
{
    std::string_view source;
    std::span<const separator> separators;
    std::string_view value;
    std::size_t at;
    std::size_t taken;
    std::size_t indent;
    bool folded;
    bool met;
    std::string out;
};

bool is_break(std::string_view source, std::size_t at)
{
    return at < source.size() && (source[at] == '\n' || source[at] == '\r');
}

bool is_blank(std::string_view source, std::size_t at)
{
    return at < source.size() && (source[at] == ' ' || source[at] == '\t');
}

std::size_t spaces_from(std::string_view source, std::size_t at)
{
    return std::min(source.find_first_not_of(' ', at), source.size()) - at;
}

std::size_t past_break(std::string_view source, std::size_t at)
{
    return at + (source.substr(at, 2) == "\r\n" ? 2u : 1u);
}

std::string break_taken(block_walk &w)
{
    std::string spelled = break_spelled(w.source, w.at, w.separators);
    w.met               = w.met || spelled != "\n";
    return spelled;
}

// A line holding only spaces is empty where they do not pass the indentation; past it, the spaces are text.
bool empty_line_at(const block_walk &w)
{
    return is_break(w.source, w.at + std::min(spaces_from(w.source, w.at), w.indent));
}

bool content_at(const block_walk &w)
{
    return spaces_from(w.source, w.at) >= w.indent && w.at + w.indent < w.source.size() && !is_break(w.source, w.at + w.indent);
}

bool taken_as(block_walk &w, std::string_view written)
{
    if(w.value.substr(w.taken, written.size()) != written)
        return false;
    w.taken += written.size();
    return true;
}

bool text_taken(block_walk &w)
{
    const std::size_t end  = std::min(w.source.find_first_of("\r\n", w.at), w.source.size());
    const std::size_t from = w.taken;
    if(!taken_as(w, w.source.substr(w.at + w.indent, end - w.at - w.indent)))
        return false;
    w.at = end;
    w.out += w.value.substr(from, w.taken - from);
    return true;
}

void empty_lines_taken(block_walk &w, line_breaks &read)
{
    for(; empty_line_at(w); ++read.count)
    {
        w.at += std::min(spaces_from(w.source, w.at), w.indent);
        read.later += break_taken(w);
    }
}

// The parser folds as YAML 1.2 does: between two lines neither leading with a blank, a lone break is a space and a
// break before empty lines is dropped. YAML 1.1 folds a line feed alone so; any other break is kept as itself.
bool junction_taken(block_walk &w, const line_breaks &breaks, bool folds)
{
    if(!taken_as(w, folds && breaks.count == 0 ? std::string(" ") : std::string(breaks.count + (folds ? 0u : 1u), '\n')))
        return false;
    w.out += folds && breaks.first == "\n" ? std::string(breaks.count == 0 ? " " : "") : breaks.first;
    w.out += breaks.later;
    return true;
}

// The final breaks are written from the source by the chomping indicator. The parser's are set aside: after a folded
// scalar it drops one kept empty line, and folds a last line of the indentation's spaces alone into a space.
bool tail_taken(block_walk &w, const line_breaks &breaks, char chomping)
{
    if(w.value.find_first_not_of("\n ", w.taken) != std::string_view::npos)
        return false;
    if(chomping != '-')
        w.out += breaks.first;
    if(chomping == '+')
        w.out += breaks.later;
    return true;
}

bool line_taken(block_walk &w, line_breaks &breaks)
{
    const bool leads = !is_blank(w.source, w.at + w.indent);
    if(!text_taken(w))
        return false;
    breaks = line_breaks{is_break(w.source, w.at) ? break_taken(w) : std::string(), {}, 0};
    empty_lines_taken(w, breaks);
    return !content_at(w) || junction_taken(w, breaks, w.folded && leads && !is_blank(w.source, w.at + w.indent));
}

std::optional<std::string> walked(block_walk &w, char chomping)
{
    line_breaks breaks{};
    empty_lines_taken(w, breaks);
    if(content_at(w) && !taken_as(w, std::string(breaks.count, '\n')))
        return std::nullopt;
    w.out += content_at(w) ? breaks.later : std::string();
    while(content_at(w))
        if(!line_taken(w, breaks))
            return std::nullopt;
    if(!tail_taken(w, breaks, chomping) || !w.met)
        return std::nullopt;
    return std::move(w.out);
}

// The indentation is where the first content line's text begins in the parser's value; an indentation indicator may
// leave some of that line's spaces in the text.
std::optional<std::size_t> indentation(std::string_view source, std::size_t at, std::string_view value)
{
    std::size_t lines  = 0;
    std::size_t widest = 0;
    for(std::size_t spaces = spaces_from(source, at); is_break(source, at + spaces); spaces = spaces_from(source, at), ++lines)
    {
        widest = std::max(widest, spaces);
        at     = past_break(source, at + spaces);
    }
    const std::string_view text = value.substr(std::min(lines, value.size()));
    const std::size_t kept      = std::min(text.find_first_not_of(' '), text.size());
    const std::size_t spaces    = spaces_from(source, at);
    if(spaces < kept || widest > spaces - kept)
        return std::nullopt;
    return spaces - kept;
}

char chomping_of(std::string_view source, std::size_t at)
{
    const std::size_t end         = std::min(source.find_first_not_of("+-0123456789", at + 1), source.size());
    const std::string_view header = source.substr(at + 1, end - at - 1);
    return header.find('+') != std::string_view::npos ? '+' : header.find('-') != std::string_view::npos ? '-' : ' ';
}

}

// A block scalar holding a separator is read again from its source after its header line: each line's text is taken
// from the parser's value and each break written as YAML 1.1 writes it. A scalar holding none keeps the parser's value,
// and one holding no text owns every line of spaces before the next text.
std::optional<std::string> block_refolded(std::string_view value, std::string_view source, std::span<const separator> separators, std::size_t at)
{
    const std::size_t header = std::min(source.find_first_of("\r\n", at), source.size());
    if(header == source.size())
        return std::nullopt;
    const std::size_t body                  = past_break(source, header);
    const bool lines_only                   = value.find_first_not_of('\n') == std::string_view::npos;
    const std::optional<std::size_t> indent = lines_only ? std::string_view::npos : indentation(source, body, value);
    if(!indent)
        return std::nullopt;
    block_walk w{source, separators, value, body, 0, *indent, source[at] == '>', false, {}};
    return walked(w, chomping_of(source, at));
}

}
