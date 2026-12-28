#include "zip_manifests.h"

#include "meios/io/entry_name.h"

#include <map>
#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <optional>
#include <algorithm>
#include <functional>
#include <string_view>

namespace meios::detail
{

namespace
{

// A manifest is held in memory while its archive opens, where a small archive must not cost what a large file may.
constexpr std::uint64_t manifest_ceiling = 8'388'608;

struct folder_marks
{
    folder_marks()
            : ignored(false)
            , manifest()
    {
    }

    bool ignored;
    std::optional<std::reference_wrapper<const zip_entry>> manifest;
};

struct found_manifest
{
    std::string_view folder;
    std::reference_wrapper<const zip_entry> entry;
};

std::map<std::string_view, folder_marks> marked_folders(const zip_package &whole)
{
    std::map<std::string_view, folder_marks> marked;
    for(const auto &[path, entry] : whole.entries)
    {
        const std::string_view name   = path;
        const std::size_t last        = name.rfind('/') + 1;
        const std::string_view folder = name.substr(0, last);
        if(name.substr(last) == "package.xml")
            marked[folder].manifest = entry;
        else if(name.substr(last) == "CATKIN_IGNORE")
            marked[folder].ignored = true;
    }
    return marked;
}

// A folder sorts before all below it, and those stand together. The root's empty name begins none of the others, as a
// ROS walk goes on below a root that is a package or is ignored.
std::vector<found_manifest> package_manifests(const zip_package &whole)
{
    std::vector<found_manifest> found;
    std::string_view leaf;
    for(const auto &[folder, marks] : marked_folders(whole))
    {
        if(!leaf.empty() && folder.starts_with(leaf))
            continue;
        leaf = folder;
        if(marks.manifest && !marks.ignored)
            found.push_back({folder, *marks.manifest});
    }
    std::ranges::sort(found, {}, [](const found_manifest &one) { return one.entry.get().number; });
    return found;
}

unexpected<entry_refusal> refused(const zip_entry &entry, std::string reason, diagnostic_code code = diagnostic_code::archive_entry_refused)
{
    return unexpected<entry_refusal>({code, entry.name, std::move(reason)});
}

// Empty for a manifest whose data is damaged.
expected<std::optional<std::string>, entry_refusal> text_of(zip_reader &archive, const zip_entry &entry)
{
    if(entry.bytes > manifest_ceiling)
        return refused(entry, "it declares " + std::to_string(entry.bytes) + " bytes, over the ceiling of " + std::to_string(manifest_ceiling) + " bytes for a manifest",
                       diagnostic_code::archive_limit_exceeded);
    std::string text;
    const auto append = [&text](std::string_view bytes)
    {
        text += bytes;
        return true;
    };
    switch(archive.read(entry, append))
    {
        case read_outcome::whole:     return std::optional{std::move(text)};
        case read_outcome::oversized: return refused(entry, oversized_reason(entry), diagnostic_code::archive_limit_exceeded);
        case read_outcome::unread:    return refused(entry, unread_reason(), diagnostic_code::unreadable_archive);
        case read_outcome::damaged:   break;
    }
    return std::optional<std::string>{};
}

// Empty for a manifest noted as naming no package.
expected<std::optional<std::string>, entry_refusal> name_in(zip_reader &archive, const zip_entry &entry, zip_damage damage, std::vector<unlisted_manifest> &unlisted)
{
    const expected<std::optional<std::string>, entry_refusal> text = text_of(archive, entry);
    if(!text)
        return unexpected<entry_refusal>(text.error());
    if(!*text && damage == zip_damage::refuses_package)
        return refused(entry, "its data is damaged", diagnostic_code::unreadable_archive);
    if(!*text)
    {
        unlisted.push_back({entry.name, std::nullopt});
        return std::optional<std::string>{};
    }
    expected<std::string, manifest_fault> name = manifest_name(**text);
    if(name)
        return std::optional{std::move(*name)};
    unlisted.push_back({entry.name, name.error()});
    return std::optional<std::string>{};
}

std::string placed(const manifest_package &package)
{
    const std::string where = package.folder.empty() ? "at the archive's root" : "in the folder '" + shown_entry(package.folder.substr(0, package.folder.size() - 1)) + '\'';
    return "the package '" + shown_entry(package.name) + "' " + where;
}

class package_list
{
public:
    package_list()
            : m_packages()
            , m_by_folded_name()
    {
    }

    // Why the package cannot stand beside those added before it.
    std::optional<std::string> add(manifest_package package)
    {
        const auto [held, fresh] = m_by_folded_name.emplace(folded_name(package.name), m_packages.size());
        if(!fresh)
        {
            const manifest_package &first = m_packages[held->second];
            const std::string how         = first.name == package.name ? " have the same name" : " have names that differ only in letter case";
            return placed(first) + " and " + placed(package) + how;
        }
        m_packages.push_back(std::move(package));
        return std::nullopt;
    }

    std::vector<manifest_package> take()
    {
        return std::move(m_packages);
    }

private:
    std::vector<manifest_package> m_packages;
    std::map<std::string, std::size_t> m_by_folded_name;
};

}

expected<zip_manifests, entry_refusal> read_manifests(zip_reader &archive, const zip_package &whole, zip_damage damage)
{
    package_list packages;
    std::vector<unlisted_manifest> unlisted;
    for(const auto &[folder, held] : package_manifests(whole))
    {
        const zip_entry &entry                                         = held;
        const expected<std::optional<std::string>, entry_refusal> name = name_in(archive, entry, damage, unlisted);
        if(!name)
            return unexpected<entry_refusal>(name.error());
        if(!*name)
            continue;
        if(std::optional<std::string> fault = package_fault(**name))
            return refused(entry, std::move(*fault));
        if(std::optional<std::string> clash = packages.add({**name, std::string(folder)}))
            return refused(entry, std::move(*clash));
    }
    return zip_manifests{packages.take(), std::move(unlisted)};
}

}
