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

struct later_answer
{
    place_answer found;
    // The candidate under the caller's relative root, where that was looked at instead of the top-level place.
    std::optional<std::filesystem::path> led;
};

// The path in its package of the file a reference names from beside a served document; empty where it leaves the package.
std::optional<served_document> sibling_spelled(const served_document &served, const std::string &uri);

asset_place place_of(const writing_file &document, const parse_context &ctx);

// Compared where links lead, so one directory reached by two spellings is one place, and by package and path where a
// layer alone is asked.
bool same_place(const asset_place &one, const asset_place &other);

// Whether anything is there, on the disk or by the index of the tree the place lies in; a link to nothing and a status
// the filesystem could not answer both count, and so does a file that could not be unpacked.
bool occupied(const asset_place &place, const std::string &uri, const parse_context &ctx);

// The probes log nothing, so that the order of the places alone decides what is reported.
place_answer probe_candidate(const std::filesystem::path &candidate, const std::filesystem::path &document, const parse_context &ctx);

// Asks the layer that served the document and no other. Nothing where none did, and where the layer names paths and the
// spelling holds a `..`, which the disk alone resolves as the platform does.
place_answer probe_layer(const asset_place &place, const std::string &uri, const parse_context &ctx);

place_answer probe_place(const asset_place &place, const std::string &uri, const parse_context &ctx);

// A layer's root leads only a text that begins with it as the caller spelled it, which is what a find of that
// layer writes.
std::optional<std::filesystem::path> led_candidate(const std::string &uri, const parse_context &ctx);

// Beside the top-level document, then under the caller's relative root where nothing is there. A climb out of the package
// of a served one names nothing its layer could hold, so it is a miss here rather than an escape. The file is the one a
// reference written in the top-level document itself resolves to.
later_answer probe_top_level(const asset_place &top, const std::string &uri, const parse_context &ctx);

}

#endif
