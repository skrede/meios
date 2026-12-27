#ifndef HPP_GUARD_MEIOS_SOURCE_ZIP_ZIP_UNPACK_H
#define HPP_GUARD_MEIOS_SOURCE_ZIP_ZIP_UNPACK_H

#include "zip_reader.h"
#include "zip_package.h"

#include "meios/expected.h"

#include "meios/diagnostic/diagnostic_code.h"

#include <string>
#include <filesystem>
#include <string_view>
#include <system_error>

namespace meios::detail
{

// Only a zip source's scratch root holds a directory of this name.
inline constexpr std::string_view zip_tree_dir = "zip";

// The entry is the stored name, or the package's where no one entry is at fault.
struct unpack_fault
{
    diagnostic_code code;
    std::string entry;
    std::string reason;
    std::error_code native;
};

// Stages the package beside the tree and renames it into place whole, so a failure or an interrupted process leaves
// nothing where the package would be served.
expected<void, unpack_fault> unpack_package(zip_reader &archive, const std::string &name, const zip_package &package, const std::filesystem::path &scratch_root);

}

#endif
