#ifndef HPP_GUARD_MEIOS_EVAL_PYTHON_EVALUATOR_H
#define HPP_GUARD_MEIOS_EVAL_PYTHON_EVALUATOR_H

#include "meios/xacro/eval_scope.h"
#include "meios/xacro/core_evaluator.h"

#include "meios/diagnostic/log_sink.h"

#include <string>
#include <optional>
#include <string_view>

namespace meios
{

// Evaluates the subset docs/evaluation.md states, over an embedded CPython that is found, never fetched. A Python throw
// is reported as an error and a refused expression as a refusal, neither softened by eval_policy; holding no state, one
// evaluator is safe to share across concurrent loads.
class python_evaluator
{
public:
    text_outcome eval_to_text(std::string_view expr, const eval_scope &scope, log_sink &log);
};

}

#endif
