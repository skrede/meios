#ifndef HPP_GUARD_MEIOS_CORE_IO_PATH_GRAMMAR_H
#define HPP_GUARD_MEIOS_CORE_IO_PATH_GRAMMAR_H

#include <string>
#include <cstddef>
#include <optional>
#include <filesystem>
#include <string_view>

namespace meios::detail
{

// Textual rather than std::filesystem::path, so a drive spelling is judged alike on every host and a
// Windows reading is observable where the standard library has no drive grammar.
struct path_grammar
{
    bool drive_roots;
    std::string_view separators;
    // The platform reduces `x/..` before the filesystem is asked, so no link `x` names is walked for it.
    bool parent_reduced_lexically;
};

inline constexpr path_grammar posix_paths{ .drive_roots = false, .separators = "/", .parent_reduced_lexically = false };
inline constexpr path_grammar windows_paths{ .drive_roots = true, .separators = "/\\", .parent_reduced_lexically = true };
inline constexpr path_grammar native_paths = std::filesystem::path::preferred_separator == '\\' ? windows_paths : posix_paths;

inline std::size_t root_length(std::string_view text, const path_grammar &grammar = native_paths)
{
    const bool letter  = !text.empty() && ((text[0] >= 'A' && text[0] <= 'Z') || (text[0] >= 'a' && text[0] <= 'z'));
    std::size_t length = grammar.drive_roots && letter && text.size() >= 2 && text[1] == ':' ? 2 : 0;
    while(length < text.size() && grammar.separators.find(text[length]) != std::string_view::npos)
        ++length;
    return length;
}

inline bool rooted(std::string_view text, const path_grammar &grammar = native_paths)
{
    return root_length(text, grammar) != 0;
}

// A name of dots alone spells a configured root itself or a directory above it, never a package.
inline bool only_dots(std::string_view name)
{
    return !name.empty() && name.find_first_not_of('.') == std::string_view::npos;
}

// A package is named by its name alone, so a separator of any platform in it would name a nested directory.
inline std::string_view package_name_fault(std::string_view name)
{
    if(only_dots(name))
        return "this name is only dots";
    if(name.find_first_of(windows_paths.separators) != std::string_view::npos)
        return "this name holds a path separator";
    return {};
}

// A rooted package or relative part would replace the root it is joined onto rather than name a path
// under it.
inline std::optional<std::filesystem::path> join_under(const std::filesystem::path &root, std::string_view package, std::string_view relative,
                                                       const path_grammar &grammar = native_paths)
{
    if(rooted(package, grammar) || rooted(relative, grammar))
        return std::nullopt;
    std::filesystem::path candidate = root / std::string(package);
    if(!relative.empty())
        candidate /= std::string(relative);
    return candidate;
}

}

#endif
