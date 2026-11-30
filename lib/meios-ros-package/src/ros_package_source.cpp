#include "meios/ros/ros_package_source.h"

#include "meios/io/directory_source.h"

#include <string>
#include <optional>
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

}

ros_package_source::ros_package_source(std::vector<std::filesystem::path> ros1_roots, std::vector<std::filesystem::path> ament_prefixes, log_sink &log)
        : m_bases(detail::discover_packages(ros1_roots, ament_prefixes, log))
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
    const std::filesystem::path &base = entry->second.located;
    return detail::contained_file(base, package_file(base, relative), package, relative, detail::link_rule::same_package, m_log.get());
}

std::optional<resolved_asset> ros_package_source::locate(std::string_view package, std::string_view relative)
{
    const auto entry = m_bases.find(std::string(package));
    if(entry == m_bases.end())
        return std::nullopt;
    const detail::package_base &base = entry->second;
    const std::optional<resolved_asset> hit =
            detail::locate_contained(base.located, package_file(base.located, relative), package, relative, detail::link_rule::same_package, m_log.get());
    if(!hit)
        return std::nullopt;
    return detail::spelled_hit(*hit, package_file(base.spelled, relative));
}

bool ros_package_source::answers(std::string_view package, std::string_view relative) const
{
    const auto entry = m_bases.find(std::string(package));
    if(entry == m_bases.end())
        return false;
    const std::filesystem::path &base = entry->second.located;
    return detail::answers_contained(base, package_file(base, relative), package, relative, detail::link_rule::same_package);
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
