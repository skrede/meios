#ifndef HPP_GUARD_MEIOS_IO_DIRECTORY_SOURCE_H
#define HPP_GUARD_MEIOS_IO_DIRECTORY_SOURCE_H

#include "meios/io/source_lookup.h"
#include "meios/io/package_source.h"
#include "meios/io/resolved_asset.h"

#include "meios/expected.h"

#include "meios/diagnostic/log_sink.h"
#include "meios/diagnostic/operation_failure.h"

#include <vector>
#include <functional>
#include <optional>
#include <filesystem>
#include <string_view>

namespace meios
{

namespace detail
{

using contained_path_result = expected<std::optional<std::filesystem::path>, operation_failure>;

// A colcon symlink install links each installed file into its package's sources, so a directory or ROS layer admits a
// link out of its root into the looked-up package's sources; a bundle, the scratch mirror and the bundle writer do not.
enum class link_rule
{
    none,
    same_package
};

// std::filesystem::absolute answers an empty input with EINVAL on libstdc++ but with the working directory on libc++,
// so the empty case is decided here: a root that names nothing keeps naming nothing.
std::filesystem::path absolute_base(const std::filesystem::path &root);

// Only `.` elements are removed: a `..` after a link names the link target's parent, so collapsing
// it lexically could name a different directory.
std::filesystem::path configured_root(const std::filesystem::path &root);

// The first relative root whose elements lead the path answers, `.` and empty elements dropped; a root of dots alone
// leads a `.`-led path only where its leading elements reach a directory holding a `package.xml` or a `manifest.xml`.
std::optional<std::filesystem::path> led_by_relative_root(const std::filesystem::path &relative, const std::vector<std::filesystem::path> &roots);

contained_path_result try_contained_under(const std::filesystem::path &root, const std::filesystem::path &candidate);

// weakly_canonical resolves links on both sides, so an in-root link whose target leaves the root is rejected and a root
// registered through a link admits the files under its target. Logs nothing; a filesystem error fails closed.
std::optional<std::filesystem::path> contained_under(const std::filesystem::path &root, const std::filesystem::path &candidate);

// An escaping candidate is logged as a typed diagnostic and yields nullopt; for the writers into a root, which follow
// no link out of it.
std::optional<std::filesystem::path> contained_candidate(const std::filesystem::path &root, std::string_view package, std::string_view relative, log_sink &log);

// Empty where the package or the relative part is rooted, since joining either would replace the
// root rather than name a path under it.
std::optional<std::filesystem::path> package_candidate(const std::filesystem::path &root, std::string_view package, std::string_view relative);

// Both log an escape, an empty candidate counting as one; the typed form answers a failure on the error arm, the
// logging form logs it. Under the same-package rule a link may lead into the candidate's package directory.
source_lookup_result try_locate_contained(const std::filesystem::path &root, const std::optional<std::filesystem::path> &candidate, std::string_view package, std::string_view relative,
                                          link_rule rule, log_sink &log);

std::optional<resolved_asset> locate_contained(const std::filesystem::path &root, const std::optional<std::filesystem::path> &candidate, std::string_view package,
                                               std::string_view relative, link_rule rule, log_sink &log);

// Both decide containment as the lookup of the same rule does: the first answers whether the file exists, logging
// nothing; the second names the file the lookup reads, logging an escape.
bool answers_contained(const std::filesystem::path &root, const std::optional<std::filesystem::path> &candidate, std::string_view package, std::string_view relative, link_rule rule);

std::optional<std::filesystem::path> contained_file(const std::filesystem::path &root, const std::optional<std::filesystem::path> &candidate, std::string_view package,
                                                    std::string_view relative, link_rule rule, log_sink &log);

resolved_asset spelled_hit(const resolved_asset &hit, const std::optional<std::filesystem::path> &spelling);

resolved_asset spelled_hit(const resolved_asset &hit, const std::filesystem::path &written_root, std::string_view package, std::string_view relative);

}

// A candidate escaping the root is rejected unless the same-package link rule admits it. A hit carries the canonical
// root and target, which a reader following no link below the root opens, and the caller's spelling for a find.
class directory_source
{
public:
    directory_source(std::filesystem::path root, log_sink &log);

    static capability_descriptor capabilities();

    std::optional<resolved_asset> locate(std::string_view package, std::string_view relative);

    source_lookup_result try_locate(std::string_view package, std::string_view relative);

    std::optional<std::filesystem::path> path_of(std::string_view package, std::string_view relative) const;

    bool answers(std::string_view package, std::string_view relative) const;

private:
    std::filesystem::path m_root;
    std::filesystem::path m_spelled_root;
    std::reference_wrapper<log_sink> m_log;
};

namespace detail
{

template<>
struct layer_traits<directory_source>
{
    static layer_statement statement(const directory_source &)
    {
        return {true, {}};
    }
};

}

}

#endif
