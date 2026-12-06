#ifndef HPP_GUARD_MEIOS_CORE_IO_LAYER_PACKAGE_H
#define HPP_GUARD_MEIOS_CORE_IO_LAYER_PACKAGE_H

#include "beside_containment.h"

#include "meios/io/resolved_asset.h"
#include "meios/io/directory_source.h"

#include "meios/xacro/link_policy.h"

#include "meios/diagnostic/operation_failure.h"

#include <vector>
#include <optional>
#include <filesystem>
#include <string_view>

namespace meios
{
class source_stack;
class source_handle;
}

namespace meios::detail
{

// Only a layer that states the same-package link rule of itself, the directory and ROS layers, follows it;
// a bundle and any source written outside the library keep what a find they answer reads inside their root.
link_rule layer_link_rule(const source_handle &layer);

// Admits a landing whose canonical target lies in a package directory a path-naming layer holds, or under a directory
// such a layer states (its root, a ROS_PACKAGE_PATH entry, an ament prefix's share, or one packages were found under),
// each compared by its target. One escaping its package directory needs the same-package link rule.
contained_read_result admit_layer_package(source_stack &sources, const std::filesystem::path &landing);

// Judges the spelling alone, as the platform walks it, against each layer directory as stated and as its target, following
// a link only as far as the level allows. It never admits a file by itself.
bool spelled_in_layer(source_stack &sources, const std::filesystem::path &landing, link_policy links);

// spelled_in_layer's judgment, against the document's directories and the given roots.
bool spelled_in_admitting(const std::vector<std::filesystem::path> &roots, const std::filesystem::path &document, const std::filesystem::path &landing, link_policy links);

// The roots a path-naming layer's find writes before a package's directory, so a mesh text such a find wrote begins
// with one. A source with no quiet `answers` is asked through `locate`, which may log.
std::vector<std::filesystem::path> spelled_layer_roots(source_stack &sources);

// A layer folds a missing element a `..` follows as it joins, so a hit's written join is walked element by element as
// the platform resolves it; a layer serving bytes names no join and keeps the lexical reading.
std::optional<operation_failure> refuse_written_join(std::string_view relative, const resolved_asset &hit);

}

#endif
