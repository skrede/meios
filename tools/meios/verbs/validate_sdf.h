#ifndef HPP_GUARD_MEIOS_CLI_VALIDATE_SDF_H
#define HPP_GUARD_MEIOS_CLI_VALIDATE_SDF_H

#include "validate.h"

#include <vector>
#include <filesystem>

namespace meios::cli
{

// An error that leaves the topology invalid is one of connectivity, 2, and every other one is malformed, 1. The reader
// judges the topology itself, and several floating roots are no fault.
validation_report classify_sdf(const std::filesystem::path &path, const std::vector<std::filesystem::path> &roots);

}

#endif
