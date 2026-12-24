#ifndef HPP_GUARD_MEIOS_URDF_ASSET_PLACE_H
#define HPP_GUARD_MEIOS_URDF_ASSET_PLACE_H

#include "meios/urdf/parse_context.h"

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
    std::filesystem::path document;
    std::filesystem::path directory;
};

// At most one of the three holds; none does where there is nothing, or something that is not a regular file.
struct place_answer
{
    std::optional<std::filesystem::path> file;
    std::optional<operation_failure> cause;
    bool outside;
};

asset_place place_of(const std::filesystem::path &document);

// Compared where links lead, so one directory reached by two spellings is one place.
bool same_place(const asset_place &one, const asset_place &other);

// Both log nothing, so that the order of the places alone decides what is reported.
place_answer probe_candidate(const std::filesystem::path &candidate, const std::filesystem::path &document, const parse_context &ctx);

place_answer probe_place(const asset_place &place, const std::string &uri, const parse_context &ctx);

}

#endif
