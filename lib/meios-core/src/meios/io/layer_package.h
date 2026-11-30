#ifndef HPP_GUARD_MEIOS_CORE_IO_LAYER_PACKAGE_H
#define HPP_GUARD_MEIOS_CORE_IO_LAYER_PACKAGE_H

#include "beside_containment.h"

#include "meios/io/resolved_asset.h"
#include "meios/io/directory_source.h"

#include "meios/diagnostic/operation_failure.h"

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

// A bundle keeps what a find it answers reads inside its root, as its own lookup does; every other layer
// that names paths follows the same-package link rule.
link_rule layer_link_rule(const source_handle &layer);

// A landing is admitted where its canonical target lies in a directory a layer that names paths holds
// as a package's, or directly in the directory such a layer's package directories lie in; a landing
// spelled inside a package directory whose target escapes it is admitted only where that layer follows
// the same-package link rule, and only into the sources of the package the layer holds it as. Every
// layer is asked quietly.
contained_read_result admit_layer_package(source_stack &sources, const std::filesystem::path &landing);

// A layer folds a missing element a `..` follows as it joins, so a hit's written join is walked element
// by element the way the platform resolves the path; a layer serving bytes names no join and keeps the
// lexical reading.
std::optional<operation_failure> refuse_written_join(std::string_view relative, const resolved_asset &hit);

}

#endif
