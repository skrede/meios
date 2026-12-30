#ifndef HPP_GUARD_MEIOS_LOAD_LOAD_OUTCOME_H
#define HPP_GUARD_MEIOS_LOAD_LOAD_OUTCOME_H

#include "meios/load/load_result.h"

#include "meios/io/source_stack.h"

#include "meios/sink/world_recorder.h"

#include "meios/diagnostic/log_sink.h"
#include "meios/diagnostic/load_error.h"
#include "meios/diagnostic/completeness.h"
#include "meios/diagnostic/diagnostic_code.h"
#include "meios/diagnostic/source_location.h"
#include "meios/diagnostic/operation_failure.h"
#include "meios/diagnostic/capturing_log_sink.h"
#include "meios/diagnostic/captured_diagnostic.h"

#include "meios/expected.h"

#include <string>
#include <vector>
#include <optional>
#include <filesystem>

namespace meios::detail
{

source_stack sources_of(const std::vector<std::filesystem::path> &roots, log_sink &log);

// A record logged through an overload that carries no location names no document, which
// leaves a consumer nothing to resolve; the loaded file is the only file it can be from.
std::vector<captured_diagnostic> anchored(std::vector<captured_diagnostic> records, const std::filesystem::path &path);

unexpected<load_error> failed_load(source_location loc, std::string message, diagnostic_code code, std::vector<captured_diagnostic> records,
                                   std::optional<operation_failure> cause = std::nullopt);

expected<load_result, load_error> assembled(world_recorder &recorder, capture_window &window, const std::filesystem::path &path, completeness withheld);

}

#endif
