#include "meios/io/scratch_operations.h"

#include <string>
#include <optional>
#include <algorithm>
#include <filesystem>
#include <string_view>
#include <system_error>

namespace meios::detail
{

namespace
{

// Staging stays inside the scratch root since a rename across filesystems fails, and outside the mirrored tree since a
// staging path there can be another entry's. Its name is deterministic: the directory is already unpredictable and
// owner-narrowed, so a random name would only spend path budget against Windows' 260-character limit.
std::filesystem::path publication_temporary(const std::filesystem::path &root)
{
    return root / scratch_staging_dir / scratch_staging_file;
}

// create_directories answers false without error for an existing directory, so only the error_code decides.
scratch_step_result prepare_directories(const std::filesystem::path &root, const std::filesystem::path &target)
{
    std::error_code entry_ec;
    std::filesystem::create_directories(target.parent_path(), entry_ec);
    if(entry_ec)
        return unexpected<operation_failure>({operation_kind::create, entry_ec});
    std::error_code staging_ec;
    std::filesystem::create_directories(root / scratch_staging_dir, staging_ec);
    if(staging_ec)
        return unexpected<operation_failure>({operation_kind::create, staging_ec});
    return {};
}

bool same_ascii_folded(std::string_view left, std::string_view right)
{
    const auto folded = [](char c) { return (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c; };
    return std::equal(left.begin(), left.end(), right.begin(), right.end(),
                      [folded](char l, char r) { return folded(l) == folded(r); });
}

scratch_step_result stage(const std::filesystem::path &temporary, const std::filesystem::path &target, std::string_view bytes, const scratch_operations &operations)
{
    const scratch_step_result written = operations.write_bytes(temporary, bytes);
    if(!written)
        return written;
    return operations.publish(temporary, target);
}

}

// The staging directory may sit on a case-folding filesystem, where a differently-cased first component names it.
bool names_scratch_staging(std::string_view package, std::string_view relative)
{
    const std::filesystem::path mirrored = (std::filesystem::path(package) / std::filesystem::path(relative)).lexically_normal();
    if(mirrored.empty())
        return false;
    const std::string leading = mirrored.begin()->string();
    return same_ascii_folded(leading, scratch_staging_dir);
}

// A trailing separator leaves an empty final component, which would make a key distinct from the plain spelling's;
// folding it back makes them one. The loop stops at a fixpoint because a filesystem root, like the empty path, is its
// own parent, and the lookup path reaches here without the offer-time guard.
scratch_key normalized_key(std::string_view package, std::string_view relative)
{
    std::filesystem::path mirrored = (std::filesystem::path(package) / std::filesystem::path(relative)).lexically_normal();
    while(!mirrored.empty() && (mirrored.filename().empty() || mirrored.filename() == std::filesystem::path(".")))
    {
        const std::filesystem::path parent = mirrored.parent_path();
        if(parent == mirrored)
            break;
        mirrored = parent;
    }
    return {mirrored.parent_path().generic_string(), mirrored.filename().generic_string()};
}

// A rooted relative half replaces the package half rather than joining beneath it, so the root is judged here: the
// containment check sees only the composed path.
bool names_no_file_under_package(std::string_view, std::string_view relative)
{
    const std::filesystem::path named = std::filesystem::path(relative).lexically_normal();
    if(named.empty() || named.has_root_path())
        return true;
    const std::string leading = named.begin()->string();
    return leading == "." || leading == "..";
}

// The staging collision is refused at the offer, which makes it; the file that would prove it exists only later.
std::optional<std::string> unservable_offer(std::string_view package, std::string_view relative)
{
    const std::string offered = std::string(package);
    if(relative.empty())
        return "refused an entry for package \"" + offered +
                "\" offered under an empty relative path, which names the "
                "package directory rather than a file";
    if(names_scratch_staging(package, relative))
        return "refused an entry for package \"" + offered + "\" offered under \"" + std::string(relative) +
                "\", which names the directory the source stages publications in rather "
                "than a file it can serve";
    if(names_no_file_under_package(package, relative))
        return "refused an entry for package \"" + offered + "\" offered under \"" + std::string(relative) + "\", which names no file beneath that package";
    return std::nullopt;
}

// The target is never removed or truncated ahead of the rename: the path would name nothing for a window, and a caller
// still holding the old bytes is the point.
scratch_step_result publish_scratch_entry(const std::filesystem::path &root, const std::filesystem::path &target, std::string_view bytes, const scratch_operations &operations)
{
    const scratch_step_result prepared = prepare_directories(root, target);
    if(!prepared)
        return prepared;
    const std::filesystem::path temporary = publication_temporary(root);
    const scratch_step_result staged      = stage(temporary, target, bytes, operations);
    if(staged)
        return {};
    std::error_code discarded;
    std::filesystem::remove(temporary, discarded);
    return staged;
}

scratch_step_result publish_scratch_entry(const std::filesystem::path &root, const std::filesystem::path &target, std::string_view bytes)
{
    return publish_scratch_entry(root, target, bytes, default_scratch_operations());
}

}
