#include "zip_index.h"
#include "zip_validate.h"

#include <string>
#include <vector>
#include <cstddef>
#include <utility>
#include <optional>
#include <algorithm>
#include <string_view>

namespace meios::detail
{

namespace
{

bool step(const zip_package &package, std::string &at, std::string_view element)
{
    if(!package.holds_folder(at))
        return false;
    if(element.empty() || element == ".")
        return true;
    if(element == "..")
    {
        if(at.empty())
            return false;
        const std::size_t parent = at.rfind('/');
        at.erase(parent == std::string::npos ? 0 : parent);
        return true;
    }
    if(!at.empty())
        at += '/';
    at += element;
    return true;
}

}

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

zip_index zip_index::by_folder(std::vector<zip_entry> entries)
{
    zip_index index;
    for(zip_entry &entry : entries)
        index.add(std::move(entry));
    return index;
}

std::vector<std::string> zip_index::packages() const
{
    std::vector<std::string> names;
    names.reserve(m_packages.size());
    for(const auto &[name, package] : m_packages)
        names.push_back(name);
    return names;
}

const zip_package *zip_index::package(std::string_view name) const
{
    const auto held = m_packages.find(name);
    return held == m_packages.end() ? nullptr : &held->second;
}

std::optional<std::string> zip_index::rest_of(std::string_view package, std::string_view relative) const
{
    const zip_package *held = this->package(package);
    if(held == nullptr || relative.starts_with('/'))
        return std::nullopt;
    std::string at;
    for(std::size_t from = 0; from <= relative.size();)
    {
        const std::size_t end = std::min(relative.find('/', from), relative.size());
        if(!step(*held, at, relative.substr(from, end - from)))
            return std::nullopt;
        from = end + 1;
    }
    return held->holds_folder(at) || held->holds_file(at) ? std::optional{at} : std::nullopt;
}

void zip_index::add(zip_entry entry)
{
    const std::string name(plain_name(entry.name));
    const std::size_t top = name.find('/');
    if(top == std::string::npos)
        return;
    zip_package &package = m_packages[name.substr(0, top)];
    if(top + 1 < name.size())
        package.entries.emplace(name.substr(top + 1), std::move(entry));
}

}
