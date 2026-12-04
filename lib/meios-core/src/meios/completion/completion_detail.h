#ifndef HPP_GUARD_MEIOS_COMPLETION_COMPLETION_DETAIL_H
#define HPP_GUARD_MEIOS_COMPLETION_COMPLETION_DETAIL_H

#include <string>
#include <string_view>

namespace meios::detail
{

// POSIX single-quote wrapping: only the single quote stays live, closed and re-opened as '\''. Every candidate and
// description emitted into a script passes through it, so it stays inert data.
std::string shell_single_quote(std::string_view text);

std::string long_option_name(std::string_view token);

// The shells with an emitter, which are also the completion verb's fixed argument set.
std::string_view supported_shells();

}

#endif
