#ifndef HPP_GUARD_MEIOS_EVAL_UNRESTRICTED_PYTHON_EVALUATOR_H
#define HPP_GUARD_MEIOS_EVAL_UNRESTRICTED_PYTHON_EVALUATOR_H

#include "meios/xacro/eval_scope.h"
#include "meios/xacro/core_evaluator.h"

#include "meios/diagnostic/log_sink.h"

#include <string>
#include <optional>
#include <string_view>

namespace meios
{

// An expression evaluates with the process's own authority, so this is for descriptions a consumer would run as a
// script. Resolution and containment stay the restricted evaluator's; only expressions widen.
class unrestricted_python_evaluator
{
public:
    text_outcome eval_to_text(std::string_view expr, const eval_scope &scope, log_sink &log);
};

}

#endif
