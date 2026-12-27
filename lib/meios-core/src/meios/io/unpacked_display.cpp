#include "path_grammar.h"
#include "unpacked_lookup.h"

#include "meios/io/entry_name.h"
#include "meios/io/source_handle.h"
#include "meios/io/unpacked_display.h"

#include "meios/xacro/include_target.h"

#include "meios/detail/narrow_text.h"

#include <string>
#include <cstddef>
#include <utility>
#include <optional>
#include <algorithm>
#include <filesystem>
#include <string_view>

namespace meios::detail
{

namespace
{

struct root_hit
{
    std::size_t begin;
    std::size_t end;
    std::size_t stop;
};

std::size_t separator_at(std::string_view text, std::size_t at)
{
    if(at >= text.size() || (text[at] != '/' && text[at] != '\\'))
        return 0;
    return text.substr(at, 2) == "\\\\" ? 2 : 1;
}

std::string slashed(std::string_view text)
{
    std::string out;
    for(std::size_t at = 0; at < text.size();)
    {
        const std::size_t separator = separator_at(text, at);
        out += separator > 0 ? '/' : text[at];
        at += std::max<std::size_t>(separator, 1);
    }
    return out;
}

bool ends_name(char byte)
{
    return static_cast<unsigned char>(byte) < 0x20 || byte == 0x7f || std::string_view(":\"<>|?*").find(byte) != std::string_view::npos;
}

// A path in quotes ends with them, any other at the first byte that no entry's name can hold.
std::size_t path_end(std::string_view text, std::size_t begin, std::size_t from)
{
    std::string_view before = text.substr(0, begin);
    for(const std::string_view scheme : {"file:///", "file://"})
        if(before.ends_with(scheme))
            before.remove_suffix(scheme.size());
    if(!before.empty() && (before.back() == '\'' || before.back() == '"'))
        if(const std::size_t close = text.find(before.back(), from); close != std::string_view::npos)
            return close;
    return static_cast<std::size_t>(std::find_if(text.begin() + static_cast<std::ptrdiff_t>(from), text.end(), ends_name) - text.begin());
}

std::optional<std::size_t> past_root(std::string_view text, std::size_t at, std::string_view root)
{
    for(const char expected : root)
    {
        const std::size_t width = expected == '/' ? separator_at(text, at) : at < text.size() && text[at] == expected ? 1 : 0;
        if(width == 0)
            return std::nullopt;
        at += width;
    }
    return at;
}

std::optional<root_hit> find_root(std::string_view text, std::size_t from, std::string_view root)
{
    for(std::size_t at = from; at < text.size(); ++at)
        if(const std::optional<std::size_t> past = past_root(text, at, root))
            if(const std::size_t stop = path_end(text, at, *past); stop == *past || separator_at(text, *past) > 0)
                return root_hit{at, *past, stop};
    return std::nullopt;
}

// The index holds UTF-8 and a message the code page's bytes, so a package is matched as a message prints it.
std::string shown_folder(const unpacked_tree &tree, const std::string &printed)
{
    for(const unpacked_name &package : tree.listed(""))
        if(narrow_text(entry_path(package.name)) == printed)
            return tree.shown(package.name);
    return tree.shown(printed);
}

// Folded as a location is, unless the steps out leave the tree: such a path names no entry and is shown as written.
std::string shown_below(const unpacked_tree &tree, std::string_view tail)
{
    const std::string written = slashed(tail.substr(separator_at(tail, 0)));
    bool climbs               = false;
    std::string rest          = normalize_relative(written, climbs, posix_paths);
    if(climbs)
        rest = written;
    else if(!rest.empty() && written.ends_with('/'))
        rest += '/';
    const std::size_t package = std::min(rest.find('/'), rest.size());
    return shown_folder(tree, rest.substr(0, package)) + rest.substr(package);
}

std::string shown_in(const unpacked_tree &tree, const std::string &text)
{
    const std::string root = slashed(narrow_text(tree.root()));
    std::string out;
    std::size_t done            = 0;
    std::optional<root_hit> hit = find_root(text, 0, root);
    while(hit)
    {
        const std::optional<root_hit> next = find_root(text, hit->end, root);
        const std::size_t stop             = next ? std::min(hit->stop, next->begin) : hit->stop;
        out.append(text, done, hit->begin - done);
        out += shown_below(tree, std::string_view(text).substr(hit->end, stop - hit->end));
        done = stop;
        hit  = next;
    }
    return out.append(text, done);
}

}

shown_names::shown_names(const source_stack &sources)
        : m_latest()
        , m_trees()
{
    for(const source_handle &layer : sources.layers())
    {
        if(const held_tree tree = unpacked_by(layer))
            m_trees.push_back(*tree);
        std::optional<blamed_failure> failure = blamed_by(layer);
        if(failure && (!m_latest || m_latest->answered < failure->answered))
            m_latest = std::move(failure);
    }
}

bool shown_names::empty() const
{
    return m_trees.empty() && !m_latest;
}

std::filesystem::path shown_names::path(const std::filesystem::path &file) const
{
    for(const unpacked_tree &tree : m_trees)
        if(const std::optional<std::filesystem::path> rest = folded_rest(tree.root(), file))
            return entry_path(tree.shown(*rest == "." ? "" : generic_utf8(*rest)));
    return file;
}

source_location shown_names::location(const source_location &at) const
{
    return {path(at.file), at.line, at.column};
}

std::string shown_names::text(std::string message) const
{
    for(const unpacked_tree &tree : m_trees)
        message = shown_in(tree, message);
    return message;
}

std::string shown_names::text(std::string message, const std::optional<operation_failure> &cause) const
{
    message            = text(std::move(message));
    const bool blamed  = m_latest && cause && m_latest->cause.operation == cause->operation && m_latest->cause.native == cause->native;
    const bool unnamed = blamed && message.find(m_latest->shown) == std::string::npos;
    return unnamed ? message + " ('" + m_latest->shown + "')" : message;
}

}
