#ifndef HPP_GUARD_MEIOS_CORE_IO_CONTAINMENT_H
#define HPP_GUARD_MEIOS_CORE_IO_CONTAINMENT_H

#include "unpacked_lookup.h"

#include "meios/expected.h"

#include "meios/diagnostic/operation_failure.h"

#include <vector>
#include <optional>
#include <filesystem>

namespace meios::detail
{

// The root is canonical and the request its canonical target, so a reader following no link below its root opens
// exactly the file the decision admitted; a candidate the operating system cannot resolve is kept as spelled. An absent
// read has no root: the operating system finds nothing at the candidate and no admitted root holds where it would lie, or
// the candidate lies in an unpacked tree that does not hold it.
struct contained_read
{
    std::filesystem::path real;
    std::filesystem::path root;
    bool in_named_directory;
    bool absent;
};

using contained_read_result = expected<std::optional<contained_read>, operation_failure>;

struct admitted_root
{
    std::filesystem::path real;
    bool named_directory;
};

struct failed_root
{
    std::filesystem::path lexical;
    operation_failure cause;
};

// A root that failed to canonicalize is answered only for a candidate its lexical form would have held.
struct root_set
{
    std::vector<admitted_root> roots;
    std::vector<failed_root> failures;
    unpacked_trees trees;
};

// A directory that does not exist keeps its lexical form, so a lookup under it is a miss rather than a refusal.
void admit(root_set &set, const std::filesystem::path &directory, bool named_directory = false);

// A candidate lies under a root when its canonical path does. One the operating system cannot resolve is judged by
// its weak form: a root holding that form admits it, answering its own spelling, so the caller's existence check asks
// the operating system about the path as written; one no root holds is answered absent rather than refused. A tree that
// holds the candidate, as written or where links lead, is asked first: it can answer absent or a failure, and admits
// nothing by itself.
contained_read_result contain(const std::filesystem::path &candidate, const root_set &set, bool trims);

contained_read_result contain(const std::filesystem::path &candidate, const root_set &set);

contained_read_result contain_under(const std::filesystem::path &root, const std::filesystem::path &candidate);

}

#endif
