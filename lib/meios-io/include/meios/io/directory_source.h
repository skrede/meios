#ifndef HPP_GUARD_MEIOS_IO_DIRECTORY_SOURCE_H
#define HPP_GUARD_MEIOS_IO_DIRECTORY_SOURCE_H

#include "meios/io/source_lookup.h"
#include "meios/io/package_source.h"
#include "meios/io/resolved_asset.h"

#include "meios/expected.h"

#include "meios/diagnostic/log_sink.h"
#include "meios/diagnostic/operation_failure.h"

#include <span>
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

// std::filesystem::absolute answers an empty input with EINVAL on libstdc++ but with the working directory on libc++,
// so the empty case is decided here: a root that names nothing keeps naming nothing.
std::filesystem::path absolute_base(const std::filesystem::path &root);

// Only `.` elements are removed: a `..` after a link names the link target's parent, so collapsing
// it lexically could name a different directory.
std::filesystem::path configured_root(const std::filesystem::path &root);

// The first relative root whose elements lead the path answers, `.` and empty elements dropped; a root of dots alone
// leads a `.`-led path only where its leading elements reach a directory holding a `package.xml` or a `manifest.xml`.
std::optional<std::filesystem::path> led_by_relative_root(const std::filesystem::path &relative, const std::vector<std::filesystem::path> &roots);

// A symlink install links each installed file, the manifest included, into the package's sources, so the canonical directory of the
// package's `package.xml`, or of its `manifest.xml` where it has no `package.xml`, is where those files lie. A manifest name leading
// to anything but a regular file admits nothing; the plural form asks each directory under a root.
std::optional<std::filesystem::path> manifest_directory(const std::filesystem::path &package_directory);

std::vector<std::filesystem::path> manifest_directories(const std::filesystem::path &root);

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

// The typed form answers a candidate that exists outside every directory it admits as a containment refusal on the
// error arm, unlogged, and logs an empty candidate as an escape; the logging form logs both, and any other failure. One
// that names nothing is a miss in both, unlogged. A candidate is contained when its canonical path lies under the root
// or an admitted directory.
source_lookup_result try_locate_contained(const std::filesystem::path &root, const std::optional<std::filesystem::path> &candidate, std::string_view package, std::string_view relative,
                                          std::span<const std::filesystem::path> admitted, log_sink &log);

std::optional<resolved_asset> locate_contained(const std::filesystem::path &root, const std::optional<std::filesystem::path> &candidate, std::string_view package,
                                               std::string_view relative, std::span<const std::filesystem::path> admitted, log_sink &log);

// Both decide containment as the lookup does: the first answers whether the file exists, logging nothing; the second
// names the file the lookup reads, logging, as the lookup does, a file outside every directory it admits; a name
// leading to nothing is a miss, unlogged.
bool answers_contained(const std::filesystem::path &root, const std::optional<std::filesystem::path> &candidate, std::span<const std::filesystem::path> admitted);

std::optional<std::filesystem::path> contained_file(const std::filesystem::path &root, const std::optional<std::filesystem::path> &candidate, std::string_view package,
                                                    std::string_view relative, std::span<const std::filesystem::path> admitted, log_sink &log);

resolved_asset spelled_hit(const resolved_asset &hit, const std::optional<std::filesystem::path> &spelling);

resolved_asset spelled_hit(const resolved_asset &hit, const std::filesystem::path &written_root, std::string_view package, std::string_view relative);

}

// A file outside the root is refused unless it lies in the directory holding a package's manifest, where a symlink
// install links its files, and a name leading out of the root to nothing is a miss. A hit carries the canonical root
// and target, which a reader following no link below the root opens, and the caller's spelling for a find.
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
    std::vector<std::filesystem::path> m_manifest_directories;

    friend struct detail::layer_traits<directory_source>;
};

namespace detail
{

template<>
struct layer_traits<directory_source>
{
    static layer_statement statement(const directory_source &source)
    {
        return {source.m_manifest_directories, {}};
    }
};

}

}

#endif
