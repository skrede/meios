#ifndef HPP_GUARD_MEIOS_IO_SCRATCH_DIR_H
#define HPP_GUARD_MEIOS_IO_SCRATCH_DIR_H

#include "meios/expected.h"

#include "meios/diagnostic/operation_failure.h"

#include <string>
#include <utility>
#include <optional>
#include <filesystem>
#include <string_view>
#include <system_error>

namespace meios
{

// Removes its tree on destruction, catching because remove_all's error_code overload may still throw on allocation. A
// swap-based move removes an assigned-over tree once; on Windows a file open at destruction leaks the tree.
class scratch_dir
{
public:
    scratch_dir() = default;
    explicit scratch_dir(std::filesystem::path root) : m_path(std::move(root)) {}

    scratch_dir(scratch_dir &&other) noexcept { m_path.swap(other.m_path); }

    scratch_dir &operator=(scratch_dir &&other) noexcept
    {
        m_path.swap(other.m_path);
        return *this;
    }

    scratch_dir(const scratch_dir &) = delete;
    scratch_dir &operator=(const scratch_dir &) = delete;

    ~scratch_dir()
    {
        if(m_path.empty())
            return;
        try
        {
            std::error_code ec;
            std::filesystem::remove_all(m_path, ec);
        }
        catch(...)
        {
        }
    }

    const std::filesystem::path &path() const noexcept { return m_path; }

    bool valid() const noexcept { return !m_path.empty(); }

private:
    std::filesystem::path m_path;
};

namespace detail
{

using scratch_key = std::pair<std::string, std::string>;

// A sibling of the mirrored package directories, never a child, so no staging path is an entry's materialized path.
inline constexpr std::string_view scratch_staging_dir  = ".meios-staging";
inline constexpr std::string_view scratch_staging_file = "incoming";

// Lexical and normalizing, so a traversal into the staging directory is refused like the direct spelling; asked when
// the entry is offered, since an existence check races an entry not yet materialized.
bool names_scratch_staging(std::string_view package, std::string_view relative);

// Two spellings of one file answer one key. Meaningful only on a pair names_no_file_under_package answers false for.
scratch_key normalized_key(std::string_view package, std::string_view relative);

// True for a relative empty once normalized, naming the package directory, leading with `..` or rooted. It reads the
// relative alone, since one that climbs out composes to an ordinary path inside another package.
bool names_no_file_under_package(std::string_view package, std::string_view relative);

std::optional<std::string> unservable_offer(std::string_view package, std::string_view relative);

// Narrowed to its owner: a root that could not be narrowed is removed rather than served. A refusal names the failing
// step and carries its native code.
expected<std::filesystem::path, operation_failure> create_scratch_root(const std::filesystem::path &parent);

// A scratch root in the temporary directory. That directory is resolved once, since the root is reported beside resolved
// paths and must relate to them lexically; weakly, so one that survives the status step refuses at the creation step.
expected<std::filesystem::path, operation_failure> open_scratch_root();

// Stages beneath root and renames onto the target, so a reader sees the previous bytes or the new ones, never a partial
// file. A refusal names the failing step and its native code and leaves every file as the last publication left it.
expected<void, operation_failure> publish_scratch_entry(const std::filesystem::path &root, const std::filesystem::path &target, std::string_view bytes);

}

}

#endif
