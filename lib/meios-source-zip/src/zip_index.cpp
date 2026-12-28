#include "zip_index.h"

#include <string>
#include <vector>
#include <cstddef>
#include <utility>
#include <variant>
#include <optional>
#include <algorithm>
#include <functional>
#include <string_view>

namespace meios::detail
{

namespace
{

bool step(std::string &at, std::string_view element)
{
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

tree_rest cut_rest(std::string_view rest)
{
    const std::size_t end = std::min(rest.find('/'), rest.size());
    return {rest.substr(0, end), rest.substr(std::min(end + 1, rest.size()))};
}

std::optional<std::string> walked(std::string_view requested, const std::function<bool(std::string_view)> &holds_folder)
{
    std::string at;
    for(std::size_t from = 0; from <= requested.size();)
    {
        const std::size_t end = std::min(requested.find('/', from), requested.size());
        if(!holds_folder(at) || !step(at, requested.substr(from, end - from)))
            return std::nullopt;
        from = end + 1;
    }
    return at;
}

expected<zip_index, entry_refusal> zip_index::read(zip_reader &archive, std::vector<zip_entry> entries, const zip_layout &layout, zip_damage damage)
{
    const zip_package whole = whole_archive(std::move(entries));
    if(const auto *folders = std::get_if<zip_layout::folders>(&layout.m_mode))
        return by_folder(whole, folders->inner);
    if(const auto *single = std::get_if<zip_layout::single>(&layout.m_mode))
        return one_package(whole, single->name, single->inner);
    return by_manifest(archive, whole, damage);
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
    std::optional<std::string> at = walked(relative, [held](std::string_view folder) { return held->holds_folder(folder); });
    return at && (held->holds_folder(*at) || held->holds_file(*at)) ? at : std::nullopt;
}

unpacked_kind zip_index::kind_of(std::string_view rest) const
{
    if(rest.empty())
        return unpacked_kind::directory;
    const auto [name, path] = cut_rest(rest);
    const zip_package *held = package(name);
    if(held == nullptr)
        return unpacked_kind::missing;
    if(held->holds_folder(path))
        return unpacked_kind::directory;
    return held->holds_file(path) ? unpacked_kind::file : unpacked_kind::missing;
}

std::string zip_index::stored_name(std::string_view rest) const
{
    const auto [name, path] = cut_rest(rest);
    const zip_package *held = package(name);
    if(held == nullptr)
        return std::string(rest);
    if(const auto entry = held->entries.find(path); entry != held->entries.end())
        return entry->second.name;
    if(!path.empty())
        return held->prefix + std::string(path);
    return plain_name(held->prefix).empty() ? std::string() : held->prefix.substr(0, held->prefix.size() - 1);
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
        const auto [held, fresh] = index.m_packages.try_emplace(path.substr(0, top));
        zip_package &package     = held->second;
        if(fresh)
            package.prefix = folder_of(entry, std::string_view(path).substr(top + 1));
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

expected<zip_index, entry_refusal> zip_index::by_manifest(zip_reader &archive, const zip_package &whole, zip_damage damage)
{
    expected<zip_manifests, entry_refusal> manifests = read_manifests(archive, whole, damage);
    if(!manifests)
        return unexpected<entry_refusal>(manifests.error());
    zip_index index;
    index.m_unlisted = std::move(manifests->unlisted);
    for(const manifest_package &package : manifests->packages)
        index.m_packages.emplace(package.name, whole.below(package.folder));
    return index;
}

}
