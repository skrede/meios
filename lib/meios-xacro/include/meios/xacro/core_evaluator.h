#ifndef HPP_GUARD_MEIOS_XACRO_CORE_EVALUATOR_H
#define HPP_GUARD_MEIOS_XACRO_CORE_EVALUATOR_H

#include "meios/xacro/value.h"
#include "meios/xacro/eval_scope.h"
#include "meios/xacro/eval_failure_kind.h"

#include "meios/diagnostic/log_sink.h"
#include "meios/diagnostic/source_location.h"

#include <string>
#include <optional>
#include <string_view>

namespace meios
{

namespace detail
{
struct eval_session;
}

// The failure kind travels with the result, so an evaluator shared by concurrent loads keeps no failure state.
struct text_outcome
{
    std::optional<std::string> text;
    eval_failure_kind failure;
};

class core_evaluator
{
public:
    core_evaluator() : m_failed(false), m_kind(eval_failure_kind::none) {}

    value eval(std::string_view expression, const eval_scope &scope, log_sink &log,
               const source_location &at = {});

    // The session carries one load's ceilings and counters and is never shared with another load.
    value eval(std::string_view expression, const eval_scope &scope, log_sink &log,
               const source_location &at, detail::eval_session &session);

    bool failed() const { return m_failed; }

    eval_failure_kind failure_kind() const { return m_kind; }

private:
    bool              m_failed;
    eval_failure_kind m_kind;
};

}

#endif
