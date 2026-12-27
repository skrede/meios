#ifndef HPP_GUARD_MEIOS_CORE_IO_UNPACKED_LOOKUP_H
#define HPP_GUARD_MEIOS_CORE_IO_UNPACKED_LOOKUP_H

#include "meios/io/unpacked_tree.h"

#include "meios/expected.h"

#include "meios/diagnostic/operation_failure.h"

#include <string>
#include <vector>
#include <optional>
#include <filesystem>
#include <functional>

namespace meios
{
class source_stack;
}

namespace meios::detail
{

using unpacked_trees = std::vector<std::reference_wrapper<unpacked_tree>>;

// Empty where the path, folded lexically, lies in none of the trees.
using unpacked_answer = std::optional<expected<unpacked_kind, operation_failure>>;

// The path below the root, folded lexically; `.` for the root itself.
std::optional<std::filesystem::path> folded_rest(const std::filesystem::path &root, const std::filesystem::path &candidate);

std::string generic_utf8(const std::filesystem::path &path);

unpacked_trees trees_of(const source_stack &sources);

// Empty where no tree holds the path.
std::optional<std::filesystem::path> tree_root_of(const unpacked_trees &trees, const std::filesystem::path &path);

// By the index of the tree that holds the path, unpacking nothing; empty where none does.
std::optional<unpacked_kind> kind_in(const unpacked_trees &trees, const std::filesystem::path &path);
std::optional<std::vector<unpacked_name>> names_in(const unpacked_trees &trees, const std::filesystem::path &folder);

unpacked_answer ask_trees(const unpacked_trees &trees, const std::filesystem::path &candidate);

}

#endif
