#ifndef HPP_GUARD_MEIOS_SDF_LOAD_H
#define HPP_GUARD_MEIOS_SDF_LOAD_H

#include "meios/sdf/sdf_load_options.h"

#include "meios/load/load_result.h"

#include "meios/diagnostic/log_sink.h"
#include "meios/diagnostic/load_error.h"

#include "meios/expected.h"

#include <filesystem>

namespace meios
{

expected<load_result, load_error> load_sdf(const std::filesystem::path &path, const sdf_load_options &opts, log_sink &log);

expected<load_result, load_error> load_sdf(const std::filesystem::path &path, const sdf_load_options &opts = {});

}

#endif
