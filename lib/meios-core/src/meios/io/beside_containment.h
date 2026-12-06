#ifndef HPP_GUARD_MEIOS_CORE_IO_BESIDE_CONTAINMENT_H
#define HPP_GUARD_MEIOS_CORE_IO_BESIDE_CONTAINMENT_H

#include "meios/expected.h"

#include "meios/diagnostic/operation_failure.h"

#include <span>
#include <optional>
#include <filesystem>

namespace meios::detail
{

// The root is canonical and the request is the canonical target relative to it, so a reader that
// follows no link below its root opens exactly the file the decision admitted.
struct contained_read
{
    std::filesystem::path real;
    std::filesystem::path root;
    bool in_named_directory;
};

using contained_read_result = expected<std::optional<contained_read>, operation_failure>;

contained_read_result contain_under(const std::filesystem::path &root, const std::filesystem::path &candidate);

// Tries where the document was named, where it really lives, then each root in order; a directory that cannot be
// canonicalized yields to the next, failing only if none contains the target. A spelling through a non-directory fails
// with that status, through a missing element a `..` follows as a missing directory.
contained_read_result contain_beside(const std::filesystem::path &document, const std::filesystem::path &spec, std::span<const std::filesystem::path> roots = {});

// contain_beside's decision, for a spelling read beside a directory rather than a document.
contained_read_result contain_in_directory(const std::filesystem::path &directory, const std::filesystem::path &spec, std::span<const std::filesystem::path> roots = {});

std::optional<operation_failure> refuse_by_spelling(const std::filesystem::path &joined);

// The trimmed-element rule is given rather than asked of the host, so it can be exercised on any host.
std::optional<operation_failure> refuse_by_spelling(const std::filesystem::path &joined, bool trims);

// A refusal made from the spelling alone, which no configured root's copy may stand in for.
bool refused_by_spelling(const operation_failure &failure);

// Names the join only where the spelling stays inside the directory it was named in, so an escape found for it can only
// have been made by a link; an empty directory names none.
std::optional<std::filesystem::path> beside_link(const std::filesystem::path &directory, const std::filesystem::path &spec);

// Sees through symlink_status, so it names a link to nothing, which weakly_canonical reports as an
// absent file ([fs.op.weakly.canonical]); a spelling beside_link names no join for passes no link.
expected<std::optional<std::filesystem::path>, operation_failure> first_beside_link(const std::filesystem::path &directory, const std::filesystem::path &spec);

}

#endif
