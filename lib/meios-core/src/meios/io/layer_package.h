#ifndef HPP_GUARD_MEIOS_CORE_IO_LAYER_PACKAGE_H
#define HPP_GUARD_MEIOS_CORE_IO_LAYER_PACKAGE_H

#include "beside_containment.h"

#include "meios/io/resolved_asset.h"
#include "meios/io/directory_source.h"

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

// A landing is admitted where its canonical target lies in a directory a layer that names paths holds
// as a package's, or anywhere under one such a layer states: its root, a ROS_PACKAGE_PATH entry, an
// ament prefix's share, a directory under an entry a package directory was found in, or a directory
// between the two, each compared by its target where it is a link. A landing spelled inside a package
// directory whose target escapes it is admitted only where that layer follows the same-package link
// rule, and only into the sources of the package the layer holds it as. Every layer is asked quietly.
contained_read_result admit_layer_package(source_stack &sources, const std::filesystem::path &landing);

// Judged by spelling alone: no element of either path is resolved, so an alias of `directory` is not inside it.
bool spelled_inside(std::filesystem::path directory, const std::filesystem::path &normal);

// Answers the spelling alone, the landing's lexical form lying, by `spelled_inside`, under a package directory a
// layer that names paths holds or a directory a layer was configured with or found one in, each as stated and as
// its target is spelled, so it decides which link may be followed and never admits a file by itself.
bool spelled_in_layer(source_stack &sources, const std::filesystem::path &landing);

// The roots of the layers that name paths and join packages under one root, as a find renders them before
// the package name, so a mesh text such a find wrote begins with one. Every layer is asked quietly.
std::vector<std::filesystem::path> spelled_layer_roots(source_stack &sources);

// A layer folds a missing element a `..` follows as it joins, so a hit's written join is walked element
// by element the way the platform resolves the path; a layer serving bytes names no join and keeps the
// lexical reading.
std::optional<operation_failure> refuse_written_join(std::string_view relative, const resolved_asset &hit);

}

#endif
