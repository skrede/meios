#ifndef HPP_GUARD_MEIOS_CORE_IO_ADMITTED_ROOTS_H
#define HPP_GUARD_MEIOS_CORE_IO_ADMITTED_ROOTS_H

#include "containment.h"

#include <vector>
#include <filesystem>

namespace meios
{
class source_stack;
class source_handle;
}

namespace meios::detail
{

// The directory the document was named in comes first, so a candidate it holds is answered as lying beside the
// document as named, then the directory the document really lives in. An empty document admits nothing.
void admit_document(root_set &set, const std::filesystem::path &document);

void admit_package_roots(root_set &set, const std::vector<std::filesystem::path> &roots, bool with_manifests);

void admit_layers(root_set &set, source_stack &sources);

// Only the trees of the layers that unpack to disk, which admit nothing. A set holds the trees of one stack, each once.
void admit_unpacked(root_set &set, source_stack &sources);

root_set joined(root_set first, const root_set &second);

// A layer's root and the root as it was spelled, when the layer joins packages under one, and every directory its
// statement lists.
std::vector<std::filesystem::path> stated_directories(source_handle &layer);

// The roots a path-naming layer's find writes before a package's directory, so a mesh text such a find wrote begins
// with one. A source with no quiet `answers` is asked through `locate`, which may log.
std::vector<std::filesystem::path> spelled_layer_roots(source_stack &sources);

}

#endif
