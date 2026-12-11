#ifndef HPP_GUARD_MEIOS_XACRO_ATTEMPT_SNAPSHOT_H
#define HPP_GUARD_MEIOS_XACRO_ATTEMPT_SNAPSHOT_H

#include "meios/xacro/budget.h"
#include "meios/xacro/evaluator_limits.h"
#include "meios/xacro/eval_failure_kind.h"

#include "meios/diagnostic/expansion_error.h"

#include <optional>

namespace meios::detail
{

struct expand_ctx;

// An abandoned attempt leaves the load as it found it, except for the evaluation steps it spent: those
// stay charged, so the work a retry repeats is bounded by the same ceiling.
class attempt_snapshot
{
public:
    explicit attempt_snapshot(const expand_ctx &ctx);

    void restore(expand_ctx &ctx) const;

private:
    bool m_ok;
    eval_failure_kind m_failure;
    evaluator_counters m_counters;
    expansion_counters m_expansion;
    std::optional<expansion_error> m_terminal;
    std::optional<expansion_error> m_session_terminal;
};

}

#endif
