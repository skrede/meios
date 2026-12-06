#include "host_walk.h"
#include "containment.h"
#include "beside_containment.h"

#include "meios/io/directory_source.h"

#include <span>
#include <utility>
#include <iterator>
#include <optional>
#include <algorithm>
#include <filesystem>
#include <system_error>

namespace meios::detail
{

namespace
{

struct beside_directories
{
    std::filesystem::path named;
    std::filesystem::path real;
    std::error_code unresolved;
};

bool escapes(const std::filesystem::path &root, const std::filesystem::path &real)
{
    const std::filesystem::path relative = real.lexically_relative(root);
    return relative.empty() || *relative.begin() == std::filesystem::path("..");
}

std::optional<contained_read> admit(const std::filesystem::path &directory, const std::filesystem::path &candidate, std::optional<operation_failure> &retained)
{
    contained_read_result decided = contain_under(directory, candidate);
    if(decided)
        return std::move(*decided);
    if(!retained)
        retained = decided.error();
    return std::nullopt;
}

std::optional<contained_read> admit_real(const beside_directories &in, const std::filesystem::path &candidate, std::optional<operation_failure> &retained)
{
    if(!in.unresolved)
        return admit(in.real, candidate, retained);
    if(!retained)
        retained = operation_failure{operation_kind::canonicalize, in.unresolved};
    return std::nullopt;
}

bool parent_step_follows(std::filesystem::path::iterator element, std::filesystem::path::iterator end)
{
    return std::find(std::next(element), end, std::filesystem::path("..")) != end;
}

std::optional<operation_failure> missing_before_parent(const std::filesystem::path &missing)
{
    std::error_code error;
    if(std::filesystem::exists(status_as_kept(missing / "..", error)))
        return std::nullopt;
    return operation_failure{operation_kind::status, std::make_error_code(std::errc::no_such_file_or_directory)};
}

// Each element is asked, since weakly_canonical folds a `..` over a missing element or a file [fs.op.weakly.canonical]
// and only POSIX reports ENOTDIR. A missing element a `..` follows is judged by the status of the element joined with
// `..`, which POSIX refuses and Windows reduces; a file is left to the path API.
std::optional<operation_failure> refuse_by_elements(const std::filesystem::path &joined)
{
    const std::filesystem::path relative = joined.relative_path();
    std::filesystem::path prefix         = joined.root_path();
    for(auto element = relative.begin(); element != relative.end() && std::next(element) != relative.end(); ++element)
    {
        prefix /= *element;
        std::error_code error;
        const std::filesystem::file_status status = status_as_kept(prefix, error);
        if(error == std::errc::not_a_directory)
            return operation_failure{operation_kind::status, error};
        if(status.type() == std::filesystem::file_type::not_found && parent_step_follows(element, relative.end()))
            return missing_before_parent(prefix);
        if(error || status.type() == std::filesystem::file_type::not_found)
            return std::nullopt;
        if(!std::filesystem::is_directory(status) && *std::next(element) != "..")
            return operation_failure{operation_kind::status, std::make_error_code(std::errc::not_a_directory)};
    }
    return std::nullopt;
}

// The package a link was reached through is the first element of the spelling's lexical path below the root.
std::optional<std::filesystem::path> package_below(std::filesystem::path root, const std::filesystem::path &candidate)
{
    root = root.lexically_normal();
    if(!root.has_filename())
        root = root.parent_path();
    const std::filesystem::path below = candidate.lexically_normal().lexically_relative(root);
    if(below.empty() || *below.begin() == std::filesystem::path("..") || *below.begin() == std::filesystem::path("."))
        return std::nullopt;
    return *below.begin();
}

std::optional<contained_read> admit_root(const std::filesystem::path &root, const std::filesystem::path &candidate, std::optional<operation_failure> &retained)
{
    contained_read_result decided                  = contain_under(root, candidate);
    const std::optional<std::filesystem::path> own = decided && !*decided ? package_below(root, candidate) : std::nullopt;
    if(const std::optional<std::filesystem::path> manifest = own ? manifest_directory(root / *own) : std::nullopt)
        decided = contain(candidate, root_set{{admitted_root{*manifest, false}}, std::nullopt});
    if(decided)
        return std::move(*decided);
    if(!retained)
        retained = decided.error();
    return std::nullopt;
}

std::optional<contained_read> admit_beside(const beside_directories &in, const std::filesystem::path &candidate, std::span<const std::filesystem::path> roots,
                                           std::optional<operation_failure> &retained)
{
    std::optional<contained_read> found = admit(in.named, candidate, retained);
    if(found)
        found->in_named_directory = true;
    if(!found)
        found = admit_real(in, candidate, retained);
    for(auto root = roots.begin(); !found && root != roots.end(); ++root)
        found = admit_root(absolute_base(*root), candidate, retained);
    return found;
}

contained_read_result contain_within(const beside_directories &in, const std::filesystem::path &spec, std::span<const std::filesystem::path> roots)
{
    const std::filesystem::path candidate          = in.named / spec;
    const std::optional<operation_failure> refused = candidate.is_absolute() ? refuse_by_elements(candidate) : std::nullopt;
    if(refused && refused->native == std::errc::not_a_directory)
        return unexpected<operation_failure>(*refused);
    std::optional<operation_failure> retained;
    const std::optional<contained_read> found = admit_beside(in, candidate, roots, retained);
    if(found && refused)
        return unexpected<operation_failure>(*refused);
    if(found || !retained)
        return found;
    return unexpected<operation_failure>(*retained);
}

}

// Containment is only meaningful between absolute paths: canonicalizing a path with no existing prefix leaves it
// relative, and the escape test would then measure it against the working directory.
contained_read_result contain_under(const std::filesystem::path &root, const std::filesystem::path &candidate)
{
    if(!root.is_absolute() || !candidate.is_absolute())
        return std::optional<contained_read>{};
    std::error_code error;
    const std::filesystem::path base = std::filesystem::weakly_canonical(root, error);
    if(error)
        return unexpected<operation_failure>({operation_kind::canonicalize, error});
    const std::filesystem::path real = weakly_canonical_as_kept(candidate, error);
    if(error)
        return unexpected<operation_failure>({operation_kind::canonicalize, error});
    if(escapes(base, real))
        return std::optional<contained_read>{};
    return std::optional{contained_read{real, base, false}};
}

contained_read_result contain_in_directory(const std::filesystem::path &directory, const std::filesystem::path &spec, std::span<const std::filesystem::path> roots)
{
    std::error_code error;
    const std::filesystem::path real = directory.empty() ? directory : std::filesystem::weakly_canonical(directory, error);
    return contain_within({directory, real, error}, spec, roots);
}

contained_read_result contain_beside(const std::filesystem::path &document, const std::filesystem::path &spec, std::span<const std::filesystem::path> roots)
{
    std::error_code error;
    const std::filesystem::path real = document.empty() ? document : std::filesystem::weakly_canonical(document, error);
    return contain_within({document.parent_path(), real.parent_path(), error}, spec, roots);
}

std::optional<operation_failure> refuse_by_spelling(const std::filesystem::path &joined, bool trims)
{
    if(std::optional<operation_failure> trimmed = refuse_trimmed(joined, trims))
        return trimmed;
    return refuse_by_elements(joined);
}

std::optional<operation_failure> refuse_by_spelling(const std::filesystem::path &joined)
{
    return refuse_by_spelling(joined, element_trimmed_by_host());
}

bool refused_by_spelling(const operation_failure &failure)
{
    return failure.operation == operation_kind::status && (failure.native == std::errc::not_a_directory || failure.native == std::errc::no_such_file_or_directory);
}

}
