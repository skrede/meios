#ifndef HPP_GUARD_MEIOS_URDF_ASSET_PLACE_H
#define HPP_GUARD_MEIOS_URDF_ASSET_PLACE_H

#include "meios/urdf/parse_context.h"

#include "meios/detail/writing_file.h"

#include "meios/diagnostic/operation_failure.h"

#include <string>
#include <optional>
#include <filesystem>

namespace meios::detail
{

// A document as somewhere a relative reference is looked for. The directory is made absolute, so a document named by a
// bare relative path does not false-refuse its siblings, and is empty for a document with no path.
struct asset_place
{
    writing_file document;
    std::filesystem::path directory;
    // The document's layer names no paths. What lies beside its scratch copy depends on what was read before, so the
    // disk is never looked at.
    bool layer_alone;
};

// At most one of file, cause and outside holds; none does where there is nothing, or something that is not a regular
// file. A file a layer serves as bytes is shown by its package, since its path is a scratch copy's.
struct place_answer
{
    std::optional<std::filesystem::path> file;
    std::string shown;
    std::optional<operation_failure> cause;
    bool outside;
};

asset_place place_of(const writing_file &document, const parse_context &ctx);

// Compared where links lead, so one directory reached by two spellings is one place, and by package and path where a
// layer alone is asked.
bool same_place(const asset_place &one, const asset_place &other);

// Whether the disk holds anything there; a link to nothing and a status the filesystem could not answer both count.
bool occupied(const asset_place &place, const std::string &uri);

// The probes log nothing, so that the order of the places alone decides what is reported.
place_answer probe_candidate(const std::filesystem::path &candidate, const std::filesystem::path &document, const parse_context &ctx);

// Asks the layer that served the document and no other. Nothing where none did, and where the layer names paths and the
// spelling holds a `..`, which the disk alone resolves as the platform does.
place_answer probe_layer(const asset_place &place, const std::string &uri, const parse_context &ctx);

place_answer probe_place(const asset_place &place, const std::string &uri, const parse_context &ctx);

}

#endif
