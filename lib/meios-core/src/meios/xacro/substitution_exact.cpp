#include "quote_scan.h"
#include "eval_session.h"
#include "python_space.h"
#include "identifier_text.h"
#include "substitution_sinks.h"
#include "substitution_detail.h"

#include "meios/xacro/value.h"
#include "meios/xacro/structural.h"
#include "meios/xacro/eval_scope.h"
#include "meios/xacro/core_evaluator.h"
#include "meios/xacro/container_marker.h"
#include "meios/xacro/evaluator_handle.h"

#include "meios/xacro/detail/scope_read.h"

#include "meios/diagnostic/level.h"
#include "meios/diagnostic/log_sink.h"
#include "meios/diagnostic/diagnostic_code.h"
#include "meios/diagnostic/expansion_error.h"
#include "meios/diagnostic/source_location.h"

#include "meios/expected.h"

#include <memory>
#include <string>
#include <optional>
#include <filesystem>
#include <string_view>

namespace meios::detail
{

namespace
{

std::optional<value> run_core(subst_ctx &ctx, std::string_view expr, log_sink &sink)
{
    core_evaluator evaluator;
    value result  = evaluator.eval(expr, ctx.scope, sink, ctx.at, ctx.session);
    ctx.last_kind = evaluator.failed() ? evaluator.failure_kind() : eval_failure_kind::none;
    if(evaluator.failed())
        return std::nullopt;
    return result;
}

// As in eval_expr, leniency reaches an unsupported construct alone; anything else is replayed loud and stays terminal.
std::optional<value> eval_native(subst_ctx &ctx, std::string_view expr)
{
    latching_sink loud(ctx);
    if(ctx.mode == eval_policy::fail)
        return run_core(ctx, expr, loud);
    capture_sink buffer;
    std::optional<value> out = run_core(ctx, expr, buffer);
    if(out)
    {
        buffer.replay_notices(loud);
        return out;
    }
    if(ctx.last_kind != eval_failure_kind::unsupported)
        buffer.replay(loud);
    return std::nullopt;
}

// On the same terms and at the same cost as a span the scanner reaches: an exact span is one span, whichever caller
// found it.
bool scan_inner(subst_ctx &ctx, std::string_view expr, std::size_t base, std::string &out)
{
    const span_level level(ctx, nested_scan_cost);
    return level.admitted() && scan(ctx, expr, out, base);
}

// Only an injected backend writes marker bytes, so a built-in result holding one stays text for the output check to
// refuse.
value classified(const subst_ctx &ctx, std::string_view text)
{
    if(ctx.backend && marks_null(text))
        return value{};
    if(ctx.backend && marks_nonfinite(text))
        return value{ nonfinite_real(text) };
    return classify(text);
}

// Text from a bound name or an expression is reclassified alike, so an exact span and mixed text agree on what a
// numeric- or boolean-looking text means. An injected backend keeps its text path and its container transport.
value reclassified(const subst_ctx &ctx, const value &read)
{
    return read.kind() == value_kind::string && !read.is_kept_source() ? classified(ctx, *read.text()) : read;
}

std::optional<value> eval_scanned(subst_ctx &ctx, std::string_view expr, std::size_t base)
{
    std::string resolved;
    if(!scan_inner(ctx, expr, base, resolved) || refuse_spliced_source(ctx))
        return std::nullopt;
    const std::string_view body = python_stripped(resolved);
    ctx.last_kind               = eval_failure_kind::none;
    if(ctx.backend)
    {
        std::optional<std::string> text = eval_expr(ctx, body, ctx.scope);
        return text ? std::optional<value>(classified(ctx, *text)) : std::nullopt;
    }
    std::optional<value> read = eval_native(ctx, body);
    if(!read)
        return std::nullopt;
    return reclassified(ctx, *read);
}

value retained_span(std::string_view expr, eval_policy policy, log_sink &log, const source_location &at)
{
    const std::string span = "${" + std::string(expr) + '}';
    if(policy == eval_policy::warn)
        log.log(level::warn, diagnostic_code::unsupported_expression, at, "left an unsupported substitution verbatim: " + span);
    return value::make_kept_source(span);
}

}

std::optional<std::string_view> exact_expression(std::string_view raw)
{
    if(raw.size() < 3 || raw.substr(0, 2) != "${")
        return std::nullopt;
    if(find_expr_close(raw, 1) != raw.size() - 1)
        return std::nullopt;
    return raw.substr(2, raw.size() - 3);
}

std::optional<value> eval_exact(subst_ctx &ctx, std::string_view expr, std::size_t base)
{
    ctx.last_kind = eval_failure_kind::none;
    const std::optional<std::string> name = read_spelling(python_stripped(expr));
    if(name)
    {
        const name_read bound = read_name(ctx.scope, *name);
        ctx.last_kind = bound.failure;
        if(bound.failed())
            return std::nullopt;
        if(bound.bound)
            return reclassified(ctx, *bound.bound);
    }
    return eval_scanned(ctx, expr, base);
}

expected<value, expansion_error> substitute_exact(
    std::string_view expr, std::size_t base, const eval_scope &scope, source_stack &sources,
    const std::filesystem::path &document, eval_policy policy,
    const std::shared_ptr<evaluator_handle> &backend, eval_session &session, log_sink &log,
    const source_location &at)
{
    subst_ctx ctx(log, sources, scope, document, policy, backend, session, at);
    latching_sink reader(ctx);
    const anchor_guard anchor(session, at, reader);
    std::optional<value> bound = eval_exact(ctx, expr, base);
    const bool retained = !bound && ctx.last_kind == eval_failure_kind::unsupported
                       && (policy == eval_policy::warn || policy == eval_policy::skip);
    if(retained)
        return retained_span(expr, policy, log, at);
    if(bound)
        return *bound;
    if(ctx.terminal)
        return unexpected<expansion_error>(*ctx.terminal);
    return unexpected<expansion_error>(expansion_error{});
}

}
