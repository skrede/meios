#include "package_link.h"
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

bool escapes(const std::filesystem::path &root, const std::filesystem::path &real)
{
    const std::filesystem::path relative = real.lexically_relative(root);
    return relative.empty() || *relative.begin() == std::filesystem::path("..");
}

bool absent(const std::filesystem::file_status &status, const std::error_code &error)
{
    return status.type() == std::filesystem::file_type::not_found || error == std::errc::no_such_file_or_directory || error == std::errc::not_a_directory;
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

std::optional<contained_read> admit_real(const std::filesystem::path &document, const std::filesystem::path &candidate, std::optional<operation_failure> &retained)
{
    std::error_code error;
    const std::filesystem::path real = std::filesystem::weakly_canonical(document, error);
    if(!error)
        return admit(real.parent_path(), candidate, retained);
    if(!retained)
        retained = operation_failure{operation_kind::canonicalize, error};
    return std::nullopt;
}

bool parent_step_follows(std::filesystem::path::iterator element, std::filesystem::path::iterator end)
{
    return std::find(std::next(element), end, std::filesystem::path("..")) != end;
}

// The spelling is opened as written, so neither a missing element nor one that is not a directory is folded away by a `..` after it, as weakly_canonical would do
// [fs.op.weakly.canonical]. The walk asks each element rather than reading ENOTDIR, which only POSIX reports; a file a `..` follows is left to the path API.
std::optional<operation_failure> refuse_by_spelling(const std::filesystem::path &joined)
{
    const std::filesystem::path relative = joined.relative_path();
    std::filesystem::path prefix         = joined.root_path();
    for(auto element = relative.begin(); element != relative.end() && std::next(element) != relative.end(); ++element)
    {
        prefix /= *element;
        std::error_code error;
        const std::filesystem::file_status status = std::filesystem::status(prefix, error);
        if(error == std::errc::not_a_directory)
            return operation_failure{operation_kind::status, error};
        if(status.type() == std::filesystem::file_type::not_found && parent_step_follows(element, relative.end()))
            return operation_failure{operation_kind::status, std::make_error_code(std::errc::no_such_file_or_directory)};
        if(error || status.type() == std::filesystem::file_type::not_found)
            return std::nullopt;
        if(!std::filesystem::is_directory(status) && *std::next(element) != "..")
            return operation_failure{operation_kind::status, std::make_error_code(std::errc::not_a_directory)};
    }
    return std::nullopt;
}

// The package a link under a root was reached through is the first element of the spelling's lexical
// path below that root, the directory a find of it locates there.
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
    if(own)
        decided = admit_package_link(root / *own, own->string(), candidate);
    if(decided)
        return std::move(*decided);
    if(!retained)
        retained = decided.error();
    return std::nullopt;
}

std::optional<contained_read> admit_beside(const std::filesystem::path &document, const std::filesystem::path &candidate, std::span<const std::filesystem::path> roots,
                                           std::optional<operation_failure> &retained)
{
    std::optional<contained_read> found;
    if(!document.empty())
        found = admit(document.parent_path(), candidate, retained);
    if(found)
        found->in_named_directory = true;
    if(!found && !document.empty())
        found = admit_real(document, candidate, retained);
    for(auto root = roots.begin(); !found && root != roots.end(); ++root)
        found = admit_root(absolute_base(*root), candidate, retained);
    return found;
}

}

// A containment decision is only meaningful between two absolute paths: canonicalizing a
// path with no existing prefix succeeds and leaves it relative, at which point the escape
// test measures it against the process working directory rather than against a root.
contained_read_result contain_under(const std::filesystem::path &root, const std::filesystem::path &candidate)
{
    if(!root.is_absolute() || !candidate.is_absolute())
        return std::optional<contained_read>{};
    std::error_code error;
    const std::filesystem::path base = std::filesystem::weakly_canonical(root, error);
    if(error)
        return unexpected<operation_failure>({operation_kind::canonicalize, error});
    const std::filesystem::path real = std::filesystem::weakly_canonical(candidate, error);
    if(error)
        return unexpected<operation_failure>({operation_kind::canonicalize, error});
    if(escapes(base, real))
        return std::optional<contained_read>{};
    return std::optional{contained_read{real, base, false}};
}

contained_read_result contain_beside(const std::filesystem::path &document, const std::filesystem::path &spec, std::span<const std::filesystem::path> roots)
{
    const std::filesystem::path candidate          = document.parent_path() / spec;
    const std::optional<operation_failure> refused = candidate.is_absolute() ? refuse_by_spelling(candidate) : std::nullopt;
    if(refused && refused->native == std::errc::not_a_directory)
        return unexpected<operation_failure>(*refused);
    std::optional<operation_failure> retained;
    const std::optional<contained_read> found = admit_beside(document, candidate, roots, retained);
    if(found && refused)
        return unexpected<operation_failure>(*refused);
    if(found || !retained)
        return found;
    return unexpected<operation_failure>(*retained);
}

bool refused_by_spelling(const operation_failure &failure)
{
    return failure.operation == operation_kind::status && (failure.native == std::errc::not_a_directory || failure.native == std::errc::no_such_file_or_directory);
}

std::optional<std::filesystem::path> beside_link(const std::filesystem::path &document, const std::filesystem::path &spec)
{
    const std::filesystem::path normal = spec.lexically_normal();
    if(spec.has_root_path() || normal.empty() || *normal.begin() == std::filesystem::path(".."))
        return std::nullopt;
    return document.parent_path() / spec;
}

expected<std::optional<std::filesystem::path>, operation_failure> first_beside_link(const std::filesystem::path &document, const std::filesystem::path &spec)
{
    if(!beside_link(document, spec))
        return std::optional<std::filesystem::path>{};
    std::filesystem::path prefix = document.parent_path();
    for(const std::filesystem::path &element : spec)
    {
        prefix /= element;
        std::error_code error;
        const std::filesystem::file_status status = std::filesystem::symlink_status(prefix, error);
        if(absent(status, error))
            return std::optional<std::filesystem::path>{};
        if(error)
            return unexpected<operation_failure>({operation_kind::status, error});
        if(std::filesystem::is_symlink(status))
            return std::optional{prefix};
    }
    return std::optional<std::filesystem::path>{};
}

}
