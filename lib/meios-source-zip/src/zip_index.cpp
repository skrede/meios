#include "zip_index.h"

#include <string>
#include <vector>
#include <cstddef>
#include <utility>
#include <variant>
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

unexpected<entry_refusal> refused(std::string reason)
{
    return unexpected<entry_refusal>({diagnostic_code::archive_entry_refused, std::nullopt, std::move(reason)});
}

// An inner folder as the caller gave it, with its closing slash; the archive's root stays empty.
expected<std::string, entry_refusal> closed_folder(const zip_package &whole, std::string_view inner)
{
    if(inner.empty())
        return std::string();
    const std::string folder(inner.substr(0, inner.size() - (inner.ends_with('/') ? 1 : 0)));
    if(!folder.empty() && whole.holds_folder(folder))
        return folder + '/';
    if(whole.holds_file(folder))
        return refused("the inner folder asked for, '" + shown_entry(inner) + "', is a file in it");
    return refused("it holds no folder of the exact name '" + shown_entry(inner) + "'");
}

}

expected<zip_index, entry_refusal> zip_index::read(zip_reader &archive, std::vector<zip_entry> entries, const zip_layout &layout)
{
    const zip_package whole = whole_archive(std::move(entries));
    if(const auto *folders = std::get_if<zip_layout::folders>(&layout.m_mode))
        return by_folder(whole, folders->inner);
    if(const auto *single = std::get_if<zip_layout::single>(&layout.m_mode))
        return one_package(whole, single->name, single->inner);
    return by_manifest(archive, whole);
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

const std::vector<unlisted_manifest> &zip_index::unlisted() const
{
    return m_unlisted;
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

expected<zip_index, entry_refusal> zip_index::by_folder(const zip_package &whole, std::string_view inner)
{
    const expected<std::string, entry_refusal> folder = closed_folder(whole, inner);
    if(!folder)
        return unexpected<entry_refusal>(folder.error());
    zip_index index;
    zip_package inside = whole.below(*folder);
    for(auto &[path, entry] : inside.entries)
    {
        const std::size_t top = path.find('/');
        if(top == std::string::npos)
            continue;
        zip_package &package = index.m_packages[path.substr(0, top)];
        if(top + 1 < path.size())
            package.entries.emplace_hint(package.entries.end(), path.substr(top + 1), std::move(entry));
    }
    return index;
}

expected<zip_index, entry_refusal> zip_index::one_package(const zip_package &whole, const std::string &name, std::string_view inner)
{
    if(std::optional<std::string> fault = package_fault(name))
        return refused(std::move(*fault));
    const expected<std::string, entry_refusal> folder = closed_folder(whole, inner);
    if(!folder)
        return unexpected<entry_refusal>(folder.error());
    zip_index index;
    index.m_packages.emplace(name, whole.below(*folder));
    return index;
}

expected<zip_index, entry_refusal> zip_index::by_manifest(zip_reader &archive, const zip_package &whole)
{
    expected<zip_manifests, entry_refusal> manifests = read_manifests(archive, whole);
    if(!manifests)
        return unexpected<entry_refusal>(manifests.error());
    zip_index index;
    index.m_unlisted = std::move(manifests->unlisted);
    for(const manifest_package &package : manifests->packages)
        index.m_packages.emplace(package.name, whole.below(package.folder));
    return index;
}

}
