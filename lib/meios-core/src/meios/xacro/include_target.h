#ifndef HPP_GUARD_MEIOS_XACRO_INCLUDE_TARGET_H
#define HPP_GUARD_MEIOS_XACRO_INCLUDE_TARGET_H

#include "substitution_find.h"

#include "meios/io/path_grammar.h"

#include <string>
#include <cstddef>
#include <optional>
#include <filesystem>
#include <string_view>

namespace meios::detail
{

// A landing a find led carries that find, its rest as written in `relative`.
struct include_target
{
    std::string package;
    std::string relative;
    std::filesystem::path landing;
    std::optional<found_package> found;
};

include_target split_target(std::string_view raw);

bool is_separator(char c);

// The end of the leading elements of `text` that are exactly `directory`'s, with `.` and empty elements
// dropped and `..` kept; empty when they differ or the roots differ in kind, a drive and a separator each counted.
std::optional<std::size_t> directory_prefix(std::string_view text, std::string_view directory, const path_grammar &grammar = native_paths);

// Never rooted under the grammar: the spelling's root is removed before `..` is counted, and a drive the
// walk leaves leading is removed and what follows it walked again, so a `..` it uncovers is counted.
std::string normalize_relative(std::string_view rel, bool &escaped, const path_grammar &grammar = native_paths);

// The key is the file found, never the spelling that found it.
std::filesystem::path located_key(const std::filesystem::path &located);

struct include_lookups
{
    bool beside;
    std::optional<std::string> served_package;
};

// The spelling of the first link in `relative`, walked as written under `directory`, that a later parent step
// climbs out of; empty where none is or nothing follows the last step, where the grammar's platform reduces the
// step before the filesystem is asked, and once an element cannot be inspected.
std::optional<std::string> link_before_parent(const std::filesystem::path &directory, const std::string &relative, const path_grammar &grammar = native_paths);

std::string unresolved_message(const std::string &package, const std::string &normalized, const std::string &written, const include_lookups &asked,
                               const std::optional<std::string> &link = std::nullopt);

}

#endif
