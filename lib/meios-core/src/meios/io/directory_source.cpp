#include "meios/io/directory_source.h"

#include <utility>
#include <optional>
#include <filesystem>
#include <string_view>

namespace meios
{

directory_source::directory_source(std::filesystem::path root, log_sink &log)
        : m_root(detail::configured_root(root))
        , m_spelled_root(std::move(root))
        , m_log(log)
        , m_manifest_directories(detail::manifest_directories(m_root))
{
}

capability_descriptor directory_source::capabilities()
{
    return {source_kind::directory, false};
}

std::optional<resolved_asset> directory_source::locate(std::string_view package, std::string_view relative)
{
    const std::optional<resolved_asset> hit =
            detail::locate_contained(m_root, detail::package_candidate(m_root, package, relative), package, relative, m_manifest_directories, m_log.get());
    if(!hit)
        return std::nullopt;
    return detail::spelled_hit(*hit, m_spelled_root, package, relative);
}

source_lookup_result directory_source::try_locate(std::string_view package, std::string_view relative)
{
    const source_lookup_result hit = detail::try_locate_contained(m_root, detail::package_candidate(m_root, package, relative), package, relative, m_manifest_directories, m_log.get());
    if(!hit || !*hit)
        return hit;
    return std::optional{detail::spelled_hit(**hit, m_spelled_root, package, relative)};
}

std::optional<std::filesystem::path> directory_source::path_of(std::string_view package, std::string_view relative) const
{
    return detail::contained_file(m_root, detail::package_candidate(m_root, package, relative), package, relative, m_manifest_directories, m_log.get());
}

bool directory_source::answers(std::string_view package, std::string_view relative) const
{
    return detail::answers_contained(m_root, detail::package_candidate(m_root, package, relative), m_manifest_directories);
}

}
