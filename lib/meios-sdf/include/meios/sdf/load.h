#ifndef HPP_GUARD_MEIOS_SDF_LOAD_H
#define HPP_GUARD_MEIOS_SDF_LOAD_H

#include "meios/sdf/sdf_load_options.h"

#include "meios/load/load_result.h"

#include "meios/io/served_reference.h"

#include "meios/diagnostic/log_sink.h"
#include "meios/diagnostic/load_error.h"
#include "meios/diagnostic/capturing_log_sink.h"

#include "meios/expected.h"

#include <filesystem>

namespace meios
{

class source_stack;

expected<load_result, load_error> load_sdf(const std::filesystem::path &path, const sdf_load_options &opts, log_sink &log);

// Build the caller's sources against this same capture: a source reports through the sink it was constructed with, so
// otherwise the load can neither see nor refuse on its errors.
expected<load_result, load_error> load_sdf(const std::filesystem::path &path, const sdf_load_options &opts, source_stack &sources, capturing_log_sink &log);

// The layer that answers the document is the one its relative paths are asked of. A layer serving bytes owns the files
// the model then names, so keep the stack as long as the model.
expected<load_result, load_error> load_sdf(const served_reference &document, const sdf_load_options &opts, source_stack &sources, capturing_log_sink &log);

expected<load_result, load_error> load_sdf(const std::filesystem::path &path, const sdf_load_options &opts = {});

}

#endif
