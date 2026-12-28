#ifndef HPP_GUARD_MEIOS_SOURCE_ZIP_ZIP_VALIDATE_H
#define HPP_GUARD_MEIOS_SOURCE_ZIP_ZIP_VALIDATE_H

#include "zip_reader.h"

#include "meios/source_zip/zip_options.h"

#include "meios/expected.h"

#include "meios/diagnostic/diagnostic_code.h"

#include <string>
#include <vector>
#include <cstdint>
#include <optional>
#include <string_view>

namespace meios::detail
{

// The entry is the stored name, absent where the archive as a whole is at fault; the reason stands as a clause of its own.
struct entry_refusal
{
    diagnostic_code code;
    std::optional<std::string> entry;
    std::string reason;
};

// Without the one leading `./` that bsdtar writes before every name. The entry `./` itself names nothing.
std::string_view plain_name(std::string_view stored);

// A stored name as printable text: control characters and stray bytes are escaped, so that a name can neither begin a
// line of its own in a log nor drive a terminal.
std::string shown_entry(std::string_view stored);

// Why a caller or a manifest cannot give a package this name. It becomes the name of one folder on disk.
std::optional<std::string> package_fault(std::string_view name);

// Asked before the names are read, which costs time and memory for each.
expected<void, entry_refusal> validate_count(std::uint64_t entries, const zip_options &options);

// Judges every entry before any is used. The first fault in archive order is the answer, and collisions between names
// come after every fault of a single entry.
expected<void, entry_refusal> validate_entries(const std::vector<zip_entry> &entries, std::uint64_t archive_bytes, const zip_options &options);

}

#endif
