#ifndef HPP_GUARD_MEIOS_SOURCE_ZIP_ZIP_COLLISIONS_H
#define HPP_GUARD_MEIOS_SOURCE_ZIP_ZIP_COLLISIONS_H

#include "zip_reader.h"
#include "zip_validate.h"

#include <vector>
#include <cstdint>
#include <optional>

namespace meios::detail
{

// The first entry that takes the place of an earlier one: the same name again, a name that is a file here and a folder
// there, or one that differs, itself or in a folder above it, in letter case alone.
std::optional<entry_refusal> find_collision(const std::vector<zip_entry> &entries);

// The entry, in the order of names, with which more folders than the ceiling are implied by a name and not listed.
std::optional<entry_refusal> find_implied_past(const std::vector<zip_entry> &entries, std::uint64_t ceiling);

}

#endif
