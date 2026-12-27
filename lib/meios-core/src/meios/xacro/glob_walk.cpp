#include "glob_walk.h"
#include "glob_match.h"
#include "glob_listing.h"
#include "include_target.h"

#include "meios/detail/narrow_text.h"

#include <span>
#include <string>
#include <vector>
#include <cstddef>
#include <optional>
#include <algorithm>
#include <filesystem>
#include <functional>
#include <string_view>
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

// Python's glob hides a dot name from a component not opening with a dot, and lists only directories, links followed, before a later component.
// Only a name with no UTF-8 spelling, an unpaired surrogate on Windows, is passed over. One the active code page cannot spell
// stays in the list, though no narrow path reopens its UTF-8 text, so that match's include fails as a missing file.
std::optional<std::string> admitted(const std::filesystem::path &found, const std::function<bool()> &is_folder, remaining rest, glob_case rule)
try
{
    const std::u8string utf8 = found.u8string();
    const std::string name(reinterpret_cast<const char *>(utf8.data()), utf8.size());
    const bool hidden = name.starts_with('.') && !rest.front().starts_with('.');
    if(hidden || !glob_match(rest.front(), name, rule) || (rest.size() > 1 && !is_folder()))
        return std::nullopt;
    return narrow_text(found);
}
catch(const std::system_error &)
{
    return std::nullopt;
}

bool list_matches(const glob_listing &listing, const std::string &spelling, remaining rest, const std::function<bool()> &charge, std::vector<std::string> &out)
{
    const glob_case rule = listing.case_in(spelling);
    return listing.visit(spelling,
                         [&](const std::filesystem::path &found, const std::function<bool()> &is_folder)
                         {
                             if(!charge())
                                 return false;
                             if(const std::optional<std::string> name = admitted(found, is_folder, rest, rule))
                                 out.push_back(joined(spelling, *name));
                             return true;
                         });
}

std::optional<std::vector<std::string>> advance(const glob_listing &listing, const std::vector<std::string> &candidates, remaining rest, const std::function<bool()> &charge)
{
    std::vector<std::string> out;
    for(const std::string &spelling : candidates)
        if(has_glob_magic(rest.front()))
        {
            if(!list_matches(listing, spelling, rest, charge, out))
                return std::nullopt;
        }
        else if(listing.holds(joined(spelling, rest.front())))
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

std::optional<std::vector<std::string>> glob_walk(const glob_listing &listing, std::string_view pattern, const std::function<bool()> &charge)
{
    const std::vector<std::string_view> parts          = components(pattern);
    std::optional<std::vector<std::string>> candidates = std::vector<std::string>(parts.empty() ? 0 : 1);
    for(std::size_t at = 0; at < parts.size() && candidates && !candidates->empty(); ++at)
        candidates = advance(listing, *candidates, remaining(parts).subspan(at), charge);
    if(candidates)
        std::ranges::sort(*candidates, xacro_order);
    return candidates;
}

std::optional<std::vector<std::string>> glob_walk(const std::filesystem::path &base, std::string_view pattern, const std::function<bool()> &charge)
{
    return glob_walk(glob_listing(base, {}), pattern, charge);
}

}
