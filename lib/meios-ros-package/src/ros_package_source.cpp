#include "meios/ros/ros_package_source.h"

#include "meios/io/directory_source.h"

#include <map>
#include <string>
#include <vector>
#include <optional>
#include <algorithm>
#include <filesystem>
#include <string_view>

namespace meios
{

namespace
{

std::optional<std::filesystem::path> package_file(const std::filesystem::path &base, std::string_view relative)
{
    if(relative.empty())
        return base;
    return detail::package_candidate(base, "", relative);
}

std::vector<std::filesystem::path> located_entries(const std::vector<std::filesystem::path> &configured, const std::filesystem::path &below)
{
    std::vector<std::filesystem::path> located;
    for(const std::filesystem::path &entry : configured)
        if(const std::filesystem::path root = detail::configured_root(entry); !root.empty())
            located.push_back(below.empty() ? root : root / below);
    return located;
}

std::vector<std::filesystem::path> admitting_directories(const std::map<std::string, detail::package_base> &bases, const std::vector<std::filesystem::path> &ros1_roots,
                                                         const std::vector<std::filesystem::path> &ament_prefixes)
{
    std::vector<std::filesystem::path> directories  = located_entries(ros1_roots, {});
    const std::vector<std::filesystem::path> shares = located_entries(ament_prefixes, "share");
    directories.insert(directories.end(), shares.begin(), shares.end());
    for(const auto &[name, base] : bases)
        if(const std::optional<std::filesystem::path> manifest = detail::manifest_directory(base.located))
            directories.push_back(*manifest);
    std::ranges::sort(directories);
    directories.erase(std::ranges::unique(directories).begin(), directories.end());
    return directories;
}

// The crawl spells a package under its entry as configured, and the index under its prefix's share.
std::vector<std::filesystem::path> spelled_roots(const std::vector<std::filesystem::path> &ros1_roots, const std::vector<std::filesystem::path> &ament_prefixes)
{
    std::vector<std::filesystem::path> spelled;
    for(const std::filesystem::path &entry : ros1_roots)
        if(!detail::configured_root(entry).empty())
            spelled.push_back(entry);
    for(const std::filesystem::path &prefix : ament_prefixes)
        if(!detail::configured_root(prefix).empty())
            spelled.push_back(prefix / "share");
    return spelled;
}

}

ros_package_source::ros_package_source(std::vector<std::filesystem::path> ros1_roots, std::vector<std::filesystem::path> ament_prefixes, log_sink &log)
        : m_bases(detail::discover_packages(ros1_roots, ament_prefixes, log))
        , m_spelled_roots(spelled_roots(ros1_roots, ament_prefixes))
        , m_directories(admitting_directories(m_bases, ros1_roots, ament_prefixes))
        , m_log(log)
{
}

capability_descriptor ros_package_source::capabilities() const
{
    return {source_kind::directory, true};
}

std::optional<std::filesystem::path> ros_package_source::path_of(std::string_view package, std::string_view relative) const
{
    auto entry = m_bases.find(std::string(package));
    if(entry == m_bases.end())
        return std::nullopt;
    const detail::package_base &base = entry->second;
    return detail::contained_file(base.entry, package_file(base.located, relative), package, relative, m_directories, m_log.get());
}

std::optional<resolved_asset> ros_package_source::locate(std::string_view package, std::string_view relative)
{
    const auto entry = m_bases.find(std::string(package));
    if(entry == m_bases.end())
        return std::nullopt;
    const detail::package_base &base = entry->second;
    const std::optional<resolved_asset> hit = detail::locate_contained(base.entry, package_file(base.located, relative), package, relative, m_directories, m_log.get());
    if(!hit)
        return std::nullopt;
    return detail::spelled_hit(*hit, package_file(base.spelled, relative));
}

source_lookup_result ros_package_source::try_locate(std::string_view package, std::string_view relative)
{
    const auto entry = m_bases.find(std::string(package));
    if(entry == m_bases.end())
        return std::optional<resolved_asset>{};
    const detail::package_base &base = entry->second;
    const source_lookup_result hit   = detail::try_locate_contained(base.entry, package_file(base.located, relative), package, relative, m_directories, m_log.get());
    if(!hit || !*hit)
        return hit;
    return std::optional{detail::spelled_hit(**hit, package_file(base.spelled, relative))};
}

bool ros_package_source::answers(std::string_view package, std::string_view relative) const
{
    const auto entry = m_bases.find(std::string(package));
    if(entry == m_bases.end())
        return false;
    const detail::package_base &base = entry->second;
    return detail::answers_contained(base.entry, package_file(base.located, relative), m_directories);
}

detail::layer_statement detail::layer_traits<ros_package_source>::statement(const ros_package_source &source)
{
    return {source.m_directories, source.m_spelled_roots};
}

std::vector<std::string> ros_package_source::packages() const
{
    std::vector<std::string> names;
    names.reserve(m_bases.size());
    for(const auto &entry : m_bases)
        names.push_back(entry.first);
    return names;
}

}
