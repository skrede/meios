#ifndef HPP_GUARD_MEIOS_XACRO_SUBSTITUTION_H
#define HPP_GUARD_MEIOS_XACRO_SUBSTITUTION_H

#include "meios/xacro/eval_scope.h"
#include "meios/xacro/eval_policy.h"

#include "meios/diagnostic/log_sink.h"
#include "meios/diagnostic/expansion_error.h"
#include "meios/diagnostic/source_location.h"

#include "meios/expected.h"

#include <memory>
#include <string>
#include <filesystem>
#include <string_view>

namespace meios
{

class source_stack;
class evaluator_handle;

struct substitution
{
    std::string text;
};

// A terminal failure is reported once through log and returned on the error arm; a span the policy declines stays
// verbatim on the value arm. The delegating overloads add the document's anchor, fail policy and the core evaluator.
expected<substitution, expansion_error> substitute(std::string_view raw, const eval_scope &scope,
                                                   source_stack &sources,
                                                   const std::filesystem::path &document,
                                                   eval_policy policy,
                                                   const std::shared_ptr<evaluator_handle> &backend,
                                                   log_sink &log, const source_location &at);

expected<substitution, expansion_error> substitute(std::string_view raw, const eval_scope &scope,
                                                   source_stack &sources,
                                                   const std::filesystem::path &document,
                                                   eval_policy policy,
                                                   const std::shared_ptr<evaluator_handle> &backend,
                                                   log_sink &log);

expected<substitution, expansion_error> substitute(std::string_view raw, const eval_scope &scope,
                                                   source_stack &sources,
                                                   const std::filesystem::path &document,
                                                   log_sink &log);

}

#endif
