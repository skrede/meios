#include "eval_session.h"
#include "substitution_lex.h"
#include "substitution_sinks.h"
#include "substitution_detail.h"

#include "meios/xacro/substitution.h"
#include "meios/xacro/evaluator_limits.h"

#include "meios/io/unpacked_display.h"

#include "meios/urdf/load_display.h"

#include "meios/diagnostic/log_sink.h"
#include "meios/diagnostic/diagnostic_code.h"
#include "meios/diagnostic/expansion_error.h"
#include "meios/diagnostic/source_location.h"

#include "meios/expected.h"

#include <memory>
#include <string>
#include <cstddef>
#include <utility>
#include <optional>
#include <filesystem>
#include <string_view>

namespace meios
{

namespace
{

// A scan that failed without recording a cause keeps the unspecified code and an empty location, rather than a
// plausible-looking record synthesized here.
expansion_error cause_of(const detail::subst_ctx &ctx)
{
    return ctx.terminal.value_or(expansion_error{});
}

// A substitute() outside a load has no session to charge, so it gets one that lives exactly as long as the call.
struct standalone_session
{
    standalone_session() : ceilings(), session(ceilings) {}

    evaluator_limits ceilings;
    detail::eval_session session;
};

}

namespace detail
{

namespace
{

bool lex_dollar(subst_ctx &ctx, std::string_view raw, std::size_t dollar, std::string &out,
                std::size_t &cursor, std::size_t base)
{
    const char next = raw[dollar + 1];
    if(next == '$')
        return expand_dollar_run(ctx, raw, dollar, out, cursor, base);
    if(next == '{' || next == '(')
        return expand_span(ctx, raw, dollar, out, cursor, base);
    out.push_back('$');
    cursor = dollar + 1;
    return true;
}

}

bool scan(subst_ctx &ctx, std::string_view raw, std::string &out, std::size_t base)
{
    std::size_t cursor = 0;
    while(cursor < raw.size())
    {
        std::size_t dollar = raw.find('$', cursor);
        if(dollar == std::string_view::npos || dollar + 1 >= raw.size())
            break;
        out.append(raw.substr(cursor, dollar - cursor));
        if(!lex_dollar(ctx, raw, dollar, out, cursor, base))
            return false;
    }
    out.append(raw.substr(cursor));
    return true;
}

bool refuse_spliced_source(subst_ctx &ctx)
{
    if(!ctx.spliced_source)
        return false;
    if(ctx.mode == eval_policy::fail)
        refuse_terminal(ctx, diagnostic_code::unsupported_expression, "an expression reads the source text of one left unevaluated");
    ctx.last_kind = eval_failure_kind::unsupported;
    return true;
}

expected<refined_text, expansion_error> substitute_refined(
    std::string_view raw, const eval_scope &scope, source_stack &sources,
    const std::filesystem::path &document, eval_policy policy,
    const std::shared_ptr<evaluator_handle> &backend, eval_session &session, log_sink &log,
    const source_location &at, pugi::xml_node host, const std::shared_ptr<document_index> &host_index,
    std::optional<std::size_t> attr_index)
{
    subst_ctx ctx(log, sources, scope, document, policy, backend, session, at);
    // A deferred read reports its refusal into the anchor, which makes it this scan's cause too.
    latching_sink reader(ctx);
    const anchor_guard anchor(session, at, reader);
    ctx.host = host;
    ctx.host_index = host_index;
    ctx.attr_index = attr_index;
    refined_text resolved{ std::string(), false };
    if(!scan(ctx, raw, resolved.text, 0))
        return unexpected<expansion_error>(cause_of(ctx));
    resolved.kept_source = ctx.kept_source;
    return resolved;
}

}

expected<substitution, expansion_error> substitute(std::string_view raw, const eval_scope &scope,
                                                   source_stack &sources,
                                                   const std::filesystem::path &document,
                                                   eval_policy policy,
                                                   const std::shared_ptr<evaluator_handle> &backend,
                                                   log_sink &log, const source_location &at)
{
    standalone_session own;
    detail::showing_log_sink showing(sources, log);
    detail::subst_ctx ctx(showing, sources, scope, document, policy, backend, own.session, at);
    std::string out;
    if(!detail::scan(ctx, raw, out, 0))
        return unexpected<expansion_error>(detail::shown_error(cause_of(ctx), sources));
    const substitution resolved{ std::move(out) };
    return resolved;
}

expected<substitution, expansion_error> substitute(std::string_view raw, const eval_scope &scope,
                                                   source_stack &sources,
                                                   const std::filesystem::path &document,
                                                   eval_policy policy,
                                                   const std::shared_ptr<evaluator_handle> &backend,
                                                   log_sink &log)
{
    return substitute(raw, scope, sources, document, policy, backend, log,
                      source_location{ document, 0, 0 });
}

expected<substitution, expansion_error> substitute(std::string_view raw, const eval_scope &scope,
                                                   source_stack &sources,
                                                   const std::filesystem::path &document,
                                                   log_sink &log)
{
    return substitute(raw, scope, sources, document, eval_policy::fail, {}, log);
}

}
