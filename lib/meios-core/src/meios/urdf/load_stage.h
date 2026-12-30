#ifndef HPP_GUARD_MEIOS_URDF_LOAD_STAGE_H
#define HPP_GUARD_MEIOS_URDF_LOAD_STAGE_H

#include "meios/urdf/load.h"
#include "meios/urdf/load_result.h"

#include "meios/diagnostic/log_sink.h"
#include "meios/diagnostic/load_error.h"
#include "meios/diagnostic/capturing_log_sink.h"
#include "meios/diagnostic/captured_diagnostic.h"

#include "meios/expected.h"

#include <vector>
#include <filesystem>
#include <string_view>

namespace meios
{

class source_stack;

namespace detail
{

struct writing_file;
class load_stage_probe;

// The window is measured from the sink the caller's sources were built against, so a source's own failure can refuse. A
// driver reads the records there and writes to the log alone, which leads into that sink.
expected<load_result, load_error> drive_load(const std::filesystem::path &path, const urdf_load_options &opts, source_stack &sources, capture_window &window, log_sink &log);

expected<load_result, load_error> drive_text(std::string_view text, const writing_file &document, const urdf_load_options &opts, source_stack &sources, capture_window &window,
                                             log_sink &log, load_stage_probe &probe);

expected<load_result, load_error> drive_text(std::string_view text, const writing_file &document, const urdf_load_options &opts, source_stack &sources, capture_window &window,
                                             log_sink &log);

// A record logged through an overload that carries no location names no document, which
// leaves a consumer nothing to resolve; the loaded file is the only file it can be from.
std::vector<captured_diagnostic> anchored(std::vector<captured_diagnostic> records, const std::filesystem::path &path);

}

}

#endif
