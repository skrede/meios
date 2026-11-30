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

// std::filesystem::absolute answers an empty input with "" and EINVAL on libstdc++ but with the
// process working directory on libc++, so the empty case is decided here rather than delegated:
// a root that names nothing keeps naming nothing.
std::filesystem::path absolute_base(const std::filesystem::path &root);

// Only `.` elements are removed: a `..` after a link names the link target's parent, so collapsing
// it lexically could name a different directory.
std::filesystem::path configured_root(const std::filesystem::path &root);

// The first relative root whose elements lead the path answers; `.` and empty elements are dropped on both sides.
std::optional<std::filesystem::path> led_by_relative_root(const std::filesystem::path &relative, const std::vector<std::filesystem::path> &roots);

contained_path_result try_contained_under(const std::filesystem::path &root, const std::filesystem::path &candidate);

// Canonicalizes both and answers the canonicalized candidate only when it stays
// within the root, logging nothing. weakly_canonical resolves symlinks, so an
// in-root link whose real target leaves the root canonicalizes to an out-of-root
// path and is rejected here. The root is canonicalized too, so a package directory
// the ros layer registered through a link admits the files under its target; a link
// to a file inside a root is judged where it leads. A filesystem error (e.g. an
// over-long attacker path) fails closed: the candidate is rejected rather than
// accepted uncanonicalized.
std::optional<std::filesystem::path> contained_under(const std::filesystem::path &root, const std::filesystem::path &candidate);

// Joins root/package/relative and holds it to contained_under; an escaping
// candidate is rejected with a loud typed diagnostic and yields nullopt. Shared by
// the path-backed sources.
std::optional<std::filesystem::path> contained_candidate(const std::filesystem::path &root, std::string_view package, std::string_view relative, log_sink &log);

// Empty where the package or the relative part is rooted, since joining either would replace the
// root rather than name a path under it.
std::optional<std::filesystem::path> package_candidate(const std::filesystem::path &root, std::string_view package, std::string_view relative);

// Both log an escape, an empty candidate counting as one, and answer it empty; a failure is answered on the error arm by the
// typed form and logged with its cause by the logging form. The package and relative path only name the record.
source_lookup_result try_locate_contained(const std::filesystem::path &root, const std::optional<std::filesystem::path> &candidate, std::string_view package, std::string_view relative,
                                          log_sink &log);

std::optional<resolved_asset> locate_contained(const std::filesystem::path &root, const std::optional<std::filesystem::path> &candidate, std::string_view package,
                                               std::string_view relative, log_sink &log);

// Answers whether the candidate exists inside the root, an empty one never, and logs and writes nothing.
bool answers_contained(const std::filesystem::path &root, const std::optional<std::filesystem::path> &candidate);

resolved_asset spelled_hit(const resolved_asset &hit, const std::optional<std::filesystem::path> &spelling);

resolved_asset spelled_hit(const resolved_asset &hit, const std::filesystem::path &written_root, std::string_view package, std::string_view relative);

}

// Resolves package://<pkg>/<rel> against a single configured root directory,
// returning a real filesystem path (so it satisfies provides_path). A traversal
// candidate that escapes the root is rejected, never returned. A hit carries the canonical root
// and the canonical target relative to it, which is what a reader that follows no link below the
// root opens. Lookup and containment use the root made absolute with its `.` elements dropped; a hit
// also carries its path under the root as the caller wrote it, which is what a find renders.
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

}

#endif
