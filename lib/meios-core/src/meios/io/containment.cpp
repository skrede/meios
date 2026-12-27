#include "containment.h"
#include "trimmed_element.h"

#include "meios/io/directory_source.h"

#include <utility>
#include <optional>
#include <algorithm>
#include <filesystem>
#include <string_view>
#include <system_error>

namespace meios::detail
{

namespace
{

struct judged_path
{
    std::filesystem::path judged;
    std::filesystem::path real;
    bool absent;
};

bool escapes(const std::filesystem::path &root, const std::filesystem::path &judged)
{
    const std::filesystem::path relative = judged.lexically_relative(root);
    return relative.empty() || *relative.begin() == std::filesystem::path("..");
}

bool missing(const std::error_code &error)
{
    return error == std::errc::no_such_file_or_directory || error == std::errc::not_a_directory;
}

// Darwin's realpath resolves a spelling that ends in a separator after a file to that file, which open and stat refuse.
bool separator_after_file(const std::filesystem::path &candidate, const std::filesystem::path &real)
{
    std::error_code error;
    return !candidate.has_filename() && candidate.has_relative_path() && !std::filesystem::is_directory(real, error);
}

// A spelling through an element the host trims is never resolved, so the file the host would trim it to is not read.
expected<judged_path, operation_failure> judge(const std::filesystem::path &candidate, bool trims)
{
    std::error_code error;
    if(!refuse_trimmed(candidate, trims))
    {
        std::filesystem::path real = std::filesystem::canonical(candidate, error);
        if(!error && separator_after_file(candidate, real))
            error = std::make_error_code(std::errc::not_a_directory);
        if(!error)
            return judged_path{real, real, false};
        if(!missing(error))
            return unexpected<operation_failure>({operation_kind::canonicalize, error});
    }
    std::filesystem::path weak = weakly_canonical_as_kept(candidate, trims, error);
    if(error)
        return unexpected<operation_failure>({operation_kind::canonicalize, error});
    return judged_path{std::move(weak), candidate, true};
}

bool holds(const unpacked_answer &answer)
{
    return answer && *answer && **answer != unpacked_kind::missing;
}

contained_read_result withheld(const unpacked_answer &answer, const std::filesystem::path &candidate)
{
    if(!*answer)
        return unexpected<operation_failure>(answer->error());
    return std::optional{contained_read{candidate, {}, false, true}};
}

contained_read_result judged_by_roots(const judged_path &judged, const std::filesystem::path &candidate, const root_set &set)
{
    for(const admitted_root &root : set.roots)
        if(!escapes(root.real, judged.judged))
            return std::optional{contained_read{judged.real, root.real, root.named_directory, false}};
    for(const failed_root &root : set.failures)
        if(!escapes(root.lexical, judged.judged) || !escapes(root.lexical, candidate.lexically_normal()))
            return unexpected<operation_failure>(root.cause);
    if(judged.absent)
        return std::optional{contained_read{judged.real, {}, false, true}};
    return std::optional<contained_read>{};
}

}

void admit(root_set &set, const std::filesystem::path &directory, bool named_directory)
{
    if(directory.empty())
        return;
    const std::filesystem::path absolute = absolute_base(directory);
    std::error_code error;
    std::filesystem::path real = std::filesystem::weakly_canonical(absolute, error);
    if(!error)
        set.roots.push_back({std::move(real), named_directory});
    else
        set.failures.push_back({absolute.lexically_normal(), operation_failure{operation_kind::canonicalize, error}});
}

contained_read_result contain(const std::filesystem::path &candidate, const root_set &set, bool trims)
{
    if(!candidate.is_absolute())
        return std::optional<contained_read>{};
    const unpacked_answer written = ask_trees(set.trees, candidate);
    if(written && !holds(written))
        return withheld(written, candidate);
    expected<judged_path, operation_failure> judged = judge(candidate, trims);
    if(!written && judged)
        if(const unpacked_answer linked = ask_trees(set.trees, judged->judged))
        {
            if(!holds(linked))
                return withheld(linked, candidate);
            // The question may have unpacked what the first judgement did not find.
            judged = judge(candidate, trims);
        }
    if(!judged)
        return unexpected<operation_failure>(judged.error());
    return judged_by_roots(*judged, candidate, set);
}

contained_read_result contain(const std::filesystem::path &candidate, const root_set &set)
{
    return contain(candidate, set, element_trimmed_by_host());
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
    return std::optional{contained_read{real, base, false, false}};
}

std::optional<std::filesystem::path> manifest_directory(const std::filesystem::path &package_directory)
{
    for(const std::string_view name : {std::string_view{"package.xml"}, std::string_view{"manifest.xml"}})
    {
        std::error_code error;
        const std::filesystem::path manifest = std::filesystem::canonical(package_directory / name, error);
        if(!error && std::filesystem::is_regular_file(manifest, error))
            return manifest.parent_path();
    }
    return std::nullopt;
}

std::vector<std::filesystem::path> manifest_directories(const std::filesystem::path &root)
{
    std::vector<std::filesystem::path> directories;
    std::error_code error;
    for(std::filesystem::directory_iterator entry(root, error), end; !error && entry != end; entry.increment(error))
        if(const std::optional<std::filesystem::path> manifest = manifest_directory(entry->path()))
            directories.push_back(*manifest);
    std::ranges::sort(directories);
    directories.erase(std::ranges::unique(directories).begin(), directories.end());
    return directories;
}

}
