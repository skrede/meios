#ifndef HPP_GUARD_MEIOS_SOURCE_ZIP_ZIP_UNPACK_H
#define HPP_GUARD_MEIOS_SOURCE_ZIP_ZIP_UNPACK_H

#include "zip_reader.h"
#include "zip_package.h"

#include "meios/source_zip/zip_options.h"

#include "meios/expected.h"

#include "meios/diagnostic/diagnostic_code.h"

#include <string>
#include <vector>
#include <optional>
#include <filesystem>
#include <system_error>

namespace meios::detail
{

// The entry is the stored name, and absent where no one entry is at fault.
struct unpack_fault
{
    diagnostic_code code;
    std::optional<std::string> entry;
    std::string reason;
    std::error_code native;
};

// Stages the package beside the tree and renames it into place whole, so a failure or an interrupted process leaves
// nothing where the package would be served. Where damage refuses its entry alone, answers the paths in the package of
// the entries left out for it, in archive order.
expected<std::vector<std::string>, unpack_fault> unpack_package(zip_reader &archive, const std::string &name, const zip_package &package, const std::filesystem::path &scratch_root,
                                                                zip_damage damage);

}

#endif
