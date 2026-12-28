#include "zip_package.h"
#include "zip_validate.h"

#include <string>
#include <vector>
#include <cstddef>
#include <utility>
#include <iterator>
#include <string_view>

namespace meios::detail
{

bool zip_package::holds_file(std::string_view path) const
{
    return !path.ends_with('/') && entries.contains(path);
}

bool zip_package::holds_folder(std::string_view path) const
{
    if(path.empty())
        return true;
    const std::string inside = std::string(path) + '/';
    const auto first         = entries.lower_bound(inside);
    return first != entries.end() && first->first.starts_with(inside);
}

std::vector<unpacked_name> zip_package::names_in(std::string_view folder) const
{
    const std::string inside = folder.empty() ? std::string() : std::string(folder) + '/';
    std::vector<unpacked_name> names;
    for(auto at = entries.upper_bound(inside); at != entries.end() && at->first.starts_with(inside);)
    {
        const std::size_t end = at->first.find('/', inside.size());
        names.push_back({at->first.substr(inside.size(), end - inside.size()), end != std::string::npos});
        // The character after the separator begins the first key past everything in that folder.
        at = names.back().folder ? entries.lower_bound(inside + names.back().name + '0') : std::next(at);
    }
    return names;
}

zip_package zip_package::below(std::string_view folder) const
{
    zip_package inside;
    const auto first = entries.lower_bound(folder);
    if(first != entries.end() && first->first.starts_with(folder))
        inside.prefix = folder_of(first->second, std::string_view(first->first).substr(folder.size()));
    for(auto at = first; at != entries.end() && at->first.starts_with(folder); ++at)
        if(at->first.size() > folder.size())
            inside.entries.emplace_hint(inside.entries.end(), at->first.substr(folder.size()), at->second);
    return inside;
}

std::string folder_of(const zip_entry &entry, std::string_view below)
{
    return entry.name.substr(0, entry.name.size() - below.size());
}

zip_package whole_archive(std::vector<zip_entry> entries)
{
    zip_package whole;
    for(zip_entry &entry : entries)
        if(std::string name(plain_name(entry.name)); !name.empty())
            whole.entries.emplace(std::move(name), std::move(entry));
    return whole;
}

}
