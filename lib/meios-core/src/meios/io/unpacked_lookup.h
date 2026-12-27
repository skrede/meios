#ifndef HPP_GUARD_MEIOS_CORE_IO_UNPACKED_LOOKUP_H
#define HPP_GUARD_MEIOS_CORE_IO_UNPACKED_LOOKUP_H

#include "meios/io/unpacked_tree.h"

#include "meios/expected.h"

#include "meios/diagnostic/operation_failure.h"

#include <vector>
#include <optional>
#include <filesystem>
#include <functional>

namespace meios::detail
{

using unpacked_trees = std::vector<std::reference_wrapper<unpacked_tree>>;

// Empty where the path, folded lexically, lies in none of the trees.
using unpacked_answer = std::optional<expected<unpacked_kind, operation_failure>>;

unpacked_answer ask_trees(const unpacked_trees &trees, const std::filesystem::path &candidate);

}

#endif
