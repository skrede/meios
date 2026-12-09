#ifndef HPP_GUARD_MEIOS_ROS_ROS_PACKAGE_SOURCE_H
#define HPP_GUARD_MEIOS_ROS_ROS_PACKAGE_SOURCE_H

#include "meios/io/source_lookup.h"
#include "meios/io/package_source.h"
#include "meios/io/resolved_asset.h"

#include "meios/diagnostic/log_sink.h"

#include <map>
#include <string>
#include <vector>
#include <optional>
#include <filesystem>
#include <functional>
#include <string_view>

namespace meios
{

namespace detail
{

// entry is the located ROS_PACKAGE_PATH entry or prefix share the package was found under, and containment judges a
// lookup against it, never against the package's own directory, which may be a link out of every root; located is
// absolute, for lookup; spelled is the path a find writes: as configured under its prefix or root, and absolute for an
// entry that is itself a package, as rospkg records it.
struct package_base
{
    std::filesystem::path entry;
    std::filesystem::path located;
    std::filesystem::path spelled;
};

// Ament prefixes are read first and a later duplicate never overwrites, so ROS2 wins over ROS1 and the first prefix or
// root wins a collision.
std::map<std::string, package_base> discover_packages(
    const std::vector<std::filesystem::path> &ros1_roots,
    const std::vector<std::filesystem::path> &ament_prefixes, log_sink &log);

}

// Reports source_kind::directory: the kind enum is frozen and the resolution is plain path-backed lookup. A file
// outside every directory it admits is refused, and a name leading out of them to nothing is a miss.
class ros_package_source
{
public:
    ros_package_source(std::vector<std::filesystem::path> ros1_roots,
                       std::vector<std::filesystem::path> ament_prefixes, log_sink &log);

    static ros_package_source from_environment(log_sink &log);

    capability_descriptor capabilities() const;

    std::optional<resolved_asset> locate(std::string_view package, std::string_view relative);

    source_lookup_result try_locate(std::string_view package, std::string_view relative);

    bool answers(std::string_view package, std::string_view relative) const;

    std::optional<std::filesystem::path> path_of(std::string_view package,
                                                 std::string_view relative) const;

    std::vector<std::string> packages() const;

private:
    std::map<std::string, detail::package_base> m_bases;
    std::vector<std::filesystem::path> m_spelled_roots;
    std::vector<std::filesystem::path> m_directories;
    std::reference_wrapper<log_sink> m_log;

    friend struct detail::layer_traits<ros_package_source>;
};

namespace detail
{

// A file anywhere under a configured ROS_PACKAGE_PATH entry, an ament prefix's share, or the directory a found package's
// manifest really lies in, where a symlink install links the package's files, is admitted by its target.
template<>
struct layer_traits<ros_package_source>
{
    static layer_statement statement(const ros_package_source &source);
};

}

}

#endif
