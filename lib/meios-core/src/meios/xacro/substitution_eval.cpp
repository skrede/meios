#include "eval_session.h"
#include "python_space.h"
#include "identifier_text.h"
#include "substitution_sinks.h"
#include "substitution_detail.h"
#include "eval_collection_text.h"

#include "meios/xacro/value.h"
#include "meios/xacro/eval_scope.h"
#include "meios/xacro/value_render.h"
#include "meios/xacro/core_evaluator.h"
#include "meios/xacro/evaluator_handle.h"

#include "meios/xacro/detail/scope_read.h"
#include "meios/xacro/detail/scope_entry.h"

#include "meios/detail/article.h"

#include "meios/diagnostic/level.h"
#include "meios/diagnostic/log_sink.h"
#include "meios/diagnostic/diagnostic_code.h"
#include "meios/diagnostic/source_location.h"

#include <string>
#include <utility>
#include <optional>
#include <string_view>

namespace meios
{

namespace detail
{

namespace
{

text_outcome written_result(eval_session &session, const value &result, std::string_view expr, log_sink &log, const source_location &at)
{
    container_text written = python_text(session, result, log, at);
    if(written.failure == eval_failure_kind::unsupported)
        log.log(level::error, diagnostic_code::unsupported_expression, at, "the expression \"" + std::string(expr) + "\" is " + with_article(kind_name(result.kind())) + ' ' + written.refusal);
    return text_outcome{ std::move(written.text), written.failure };
}

}

text_outcome core_text_evaluator::eval_to_text(std::string_view expr, const eval_scope &scope, log_sink &log, const source_location &at)
{
    core_evaluator evaluator;
    const value result = evaluator.eval(expr, scope, log, at, m_session);
    if(evaluator.failed())
        return text_outcome{ std::nullopt, evaluator.failure_kind() };
    return written_result(m_session, result, expr, log, at);
}

static_assert(text_evaluator<core_text_evaluator>);

namespace
{

// An empty read leaves the name to the evaluator.
name_read string_property(const eval_scope &names, std::string_view name)
{
    const std::optional<std::string> spelling = read_spelling(name);
    if(!spelling)
        return name_read{ std::nullopt, eval_failure_kind::none };
    name_read read = read_name(names, *spelling);
    if(read.bound && read.bound->kind() != value_kind::string)
        read.bound.reset();
    return read;
}

std::optional<std::string> run_backend(subst_ctx &ctx, const eval_scope &names, std::string_view expr, log_sink &sink)
{
    if(ctx.backend)
    {
        relocating_sink relocate(sink, ctx.at);
        text_outcome out = ctx.backend->eval_to_text(expr, names, relocate);
        ctx.last_kind    = out.failure;
        return out.text;
    }
    text_outcome out  = ctx.core.eval_to_text(expr, names, sink, ctx.at);
    ctx.last_kind     = out.failure;
    return out.text;
}

}

// Under warn/skip the backend's diagnostics are captured: an error or a refusal is replayed and still fails, and an
// unsupported failure is left to expand_span. The loud path runs through the latch, so a terminal failure carries the
// evaluator's own code; a warning or a note about a value that resolved survives leniency, since the value reached output.
std::optional<std::string> eval_expr(subst_ctx &ctx, std::string_view expression, const eval_scope &names)
{
    std::string_view expr  = trim(expression);
    const name_read direct = string_property(names, expr);
    ctx.last_kind          = direct.failure;
    if(direct.failed())
        return std::nullopt;
    if(direct.bound)
    {
        ctx.kept_source = ctx.kept_source || direct.bound->is_kept_source();
        return direct.bound->text();
    }
    latching_sink loud(ctx);
    if(ctx.mode == eval_policy::fail)
        return run_backend(ctx, names, expr, loud);
    capture_sink buffer;
    std::optional<std::string> out = run_backend(ctx, names, expr, buffer);
    if(out)
    {
        buffer.replay_notices(loud);
        return out;
    }
    if(ctx.last_kind != eval_failure_kind::unsupported)
        buffer.replay(loud);
    return std::nullopt;
}

std::optional<std::string> eval_stripped(subst_ctx &ctx, std::string_view expression)
{
    if(refuse_spliced_source(ctx))
        return std::nullopt;
    return eval_expr(ctx, python_stripped(expression), ctx.scope);
}

}

}
