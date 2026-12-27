#include "zip_index.h"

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

void hold_folders_above(zip_package &package, const std::string &rest)
{
    package.folders.emplace();
    for(std::size_t slash = rest.find('/'); slash != std::string::npos; slash = rest.find('/', slash + 1))
        package.folders.insert(rest.substr(0, slash));
}

bool step(const zip_package &package, std::string &at, std::string_view element)
{
    if(!package.folders.contains(at))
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

expected<zip_index, misnamed_entry> zip_index::by_folder(std::vector<zip_entry> entries)
{
    zip_index index;
    for(zip_entry &entry : entries)
    {
        if(const std::optional<entry_name_fault> fault = escaping_fault(entry.name))
            return unexpected<misnamed_entry>({std::move(entry.name), *fault});
        index.add(std::move(entry));
    }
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
    return held->folders.contains(at) || held->files.contains(at) ? std::optional{at} : std::nullopt;
}

void zip_index::add(zip_entry entry)
{
    const std::size_t top = entry.name.find('/');
    if(top == std::string::npos)
        return;
    zip_package &package = m_packages[entry.name.substr(0, top)];
    std::string rest     = entry.name.substr(top + 1);
    hold_folders_above(package, rest);
    if(!entry.name.ends_with('/'))
        package.files.emplace(std::move(rest), std::move(entry));
}

}
