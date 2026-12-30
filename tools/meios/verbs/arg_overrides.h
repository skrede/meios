#ifndef HPP_GUARD_MEIOS_CLI_ARG_OVERRIDES_H
#define HPP_GUARD_MEIOS_CLI_ARG_OVERRIDES_H

#include "verbs.h"

#include "meios/diagnostic/log_sink.h"

#include <map>
#include <string>
#include <vector>

namespace meios::cli
{

bool collect_arg_overrides(const std::vector<std::string> &tokens, std::map<std::string, std::string> &args, log_sink &log);

// For an SDF document, which has nothing that an override or a setting of the evaluator could reach. A malformed override
// is an error as it is for URDF.
void warn_of_xacro_settings(const verb_context &ctx, log_sink &log);

}

#endif
