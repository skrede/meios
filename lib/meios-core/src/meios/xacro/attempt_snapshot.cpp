#include "expand_context.h"
#include "attempt_snapshot.h"

#include "meios/xacro/budget.h"
#include "meios/xacro/evaluator_limits.h"
#include "meios/xacro/eval_failure_kind.h"

#include "meios/diagnostic/expansion_error.h"

#include <cstddef>
#include <optional>

namespace meios::detail
{

attempt_snapshot::attempt_snapshot(const expand_ctx &ctx)
        : m_ok(ctx.ok)
        , m_failure(ctx.session.failure)
        , m_counters(ctx.session.counters)
        , m_expansion(ctx.counters)
        , m_terminal(ctx.terminal)
        , m_session_terminal(ctx.session.terminal)
{
}

void attempt_snapshot::restore(expand_ctx &ctx) const
{
    const std::size_t spent = ctx.session.counters.steps;
    ctx.ok = m_ok;
    ctx.session.failure = m_failure;
    ctx.session.counters = m_counters;
    ctx.session.counters.steps = spent;
    ctx.counters = m_expansion;
    ctx.terminal = m_terminal;
    ctx.session.terminal = m_session_terminal;
}

}
