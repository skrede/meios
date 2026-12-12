#include "glob_walk.h"
#include "glob_match.h"
#include "include_target.h"

#include <span>
#include <string>
#include <cstddef>
#include <utility>
#include <algorithm>
#include <system_error>

namespace meios::detail
{

namespace
{

using remaining = std::span<const std::string_view>;

std::vector<std::string_view> components(std::string_view pattern)
{
    std::vector<std::string_view> out;
    for(std::size_t start = 0, at = 0; at <= pattern.size(); ++at)
        if(at == pattern.size() || is_separator(pattern[at]))
        {
            if(at > start)
                out.push_back(pattern.substr(start, at - start));
            start = at + 1;
        }
    return out;
}

std::string joined(const std::string &spelling, std::string_view name)
{
    return spelling.empty() ? std::string(name) : spelling + '/' + std::string(name);
}

// MSVC's narrow conversion throws for a name the active code page cannot spell; its UTF-8 spelling then stands in, which
// no narrow path reopens, so that match's include fails as a missing file instead of the name leaving the list.
std::string spelled(const std::filesystem::path &name, std::string utf8)
try
{
    return name.string();
}
catch(const std::system_error &)
{
    return utf8;
}

// Python's glob hides a dot name from a component not opening with a dot, and lists only directories, links followed, before a later component.
// Only a name with no UTF-8 spelling, an unpaired surrogate on Windows, is passed over.
std::optional<std::string> admitted(const std::filesystem::directory_entry &entry, remaining rest)
try
{
    const std::u8string utf8 = entry.path().filename().u8string();
    std::string name(reinterpret_cast<const char *>(utf8.data()), utf8.size());
    std::error_code error;
    const bool hidden = name.starts_with('.') && !rest.front().starts_with('.');
    if(hidden || !glob_match(rest.front(), name) || (rest.size() > 1 && !entry.is_directory(error)))
        return std::nullopt;
    return spelled(entry.path().filename(), std::move(name));
}
catch(const std::system_error &)
{
    return std::nullopt;
}

bool list_matches(const std::filesystem::path &base, const std::string &spelling, remaining rest, const std::function<bool()> &charge, std::vector<std::string> &out)
{
    std::error_code error;
    for(std::filesystem::directory_iterator it(base / spelling, error), end; !error && it != end; it.increment(error))
    {
        if(!charge())
            return false;
        if(const std::optional<std::string> name = admitted(*it, rest))
            out.push_back(joined(spelling, *name));
    }
    return true;
}

std::optional<std::vector<std::string>> advance(const std::filesystem::path &base, const std::vector<std::string> &candidates, remaining rest, const std::function<bool()> &charge)
{
    std::vector<std::string> out;
    std::error_code error;
    for(const std::string &spelling : candidates)
        if(has_glob_magic(rest.front()))
        {
            if(!list_matches(base, spelling, rest, charge, out))
                return std::nullopt;
        }
        else if(std::filesystem::exists(std::filesystem::symlink_status(base / joined(spelling, rest.front()), error)))
            out.push_back(joined(spelling, rest.front()));
    return out;
}

// xacro sorts the matches as Python strings joined by the platform's separator, so `/` orders as that separator does.
bool xacro_order(std::string_view left, std::string_view right)
{
    const auto key = [](char c) { return static_cast<unsigned char>(c == '/' ? std::filesystem::path::preferred_separator : c); };
    return std::ranges::lexicographical_compare(left, right, std::ranges::less{}, key, key);
}

}

std::optional<std::vector<std::string>> glob_walk(const std::filesystem::path &base, std::string_view pattern, const std::function<bool()> &charge)
{
    const std::vector<std::string_view> parts          = components(pattern);
    std::optional<std::vector<std::string>> candidates = std::vector<std::string>(parts.empty() ? 0 : 1);
    for(std::size_t at = 0; at < parts.size() && candidates && !candidates->empty(); ++at)
        candidates = advance(base, *candidates, remaining(parts).subspan(at), charge);
    if(candidates)
        std::ranges::sort(*candidates, xacro_order);
    return candidates;
}

}
