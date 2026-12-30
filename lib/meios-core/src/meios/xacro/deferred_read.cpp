#include "scope_chain.h"
#include "eval_session.h"
#include "literal_read.h"
#include "deferred_read.h"
#include "expand_context.h"
#include "deferred_demand.h"
#include "deferred_message.h"
#include "structural_detail.h"
#include "substitution_detail.h"

#include "meios/xacro/value.h"
#include "meios/xacro/structural.h"
#include "meios/xacro/substitution.h"
#include "meios/xacro/eval_failure_kind.h"

#include "meios/xacro/detail/scope_entry.h"
#include "meios/xacro/detail/table_chain.h"
#include "meios/xacro/detail/scoped_exchange.h"

#include "meios/detail/document_index.h"

#include "meios/diagnostic/log_sink.h"
#include "meios/diagnostic/diagnostic_code.h"
#include "meios/diagnostic/expansion_error.h"
#include "meios/diagnostic/source_location.h"

#include "meios/expected.h"

#include <pugixml.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <utility>
#include <optional>
#include <filesystem>
#include <string_view>

namespace meios::detail
{

namespace
{

source_location definition_at(const expand_ctx &ctx, std::size_t origin)
{
    const deferred_origin &from = ctx.deferred[origin];
    if(!from.origin.index || from.host.offset_debug() < 0)
        return source_location{ from.origin.path, 0, 0 };
    return from.origin.index->node(from.host, from.origin.path);
}

// One resolution's span level, released by the same unwind that abandons it. A crossed ceiling is
// reported into the level's own sink, so the refusal names the property it stopped at.
class resolution_level
{
public:
    resolution_level(expand_ctx &ctx, std::size_t weight, const source_location &at, log_sink &log)
        : m_ctx(ctx), m_weight(weight), m_entered(ctx.session.enter_span(weight, log, at))
    {
    }

    resolution_level(const resolution_level &) = delete;
    resolution_level &operator=(const resolution_level &) = delete;

    ~resolution_level()
    {
        if(m_entered)
            m_ctx.session.leave_span(m_weight);
    }

    bool admitted() const
    {
        return m_entered;
    }

private:
    expand_ctx &m_ctx;
    std::size_t m_weight;
    bool m_entered;
};

// Kept out of substitute_level, whose frame each nested read holds and which needs only one of the two results.
std::optional<value> substitute_mixed(expand_ctx &ctx, const deferred_origin &from, std::string_view text,
                                      const source_location &at, log_sink &log)
{
    const expected<refined_text, expansion_error> mixed =
        substitute_refined(text, ctx.scope, ctx.sources, from.document, ctx.mode, ctx.backend, ctx.session, log,
                           at, from.host, from.origin.index, from.attr_index);
    return mixed ? std::optional<value>(read_literal(mixed->bound())) : std::nullopt;
}

std::optional<value> substitute_level(expand_ctx &ctx, const deferred_origin &from, std::string_view text,
                                      log_sink &log)
{
    const source_location at = locate(ctx, from.host);
    const std::optional<std::string_view> inner = exact_expression(text);
    if(!inner)
        return substitute_mixed(ctx, from, text, at, log);
    const std::size_t base = static_cast<std::size_t>(inner->data() - text.data());
    const expected<value, expansion_error> exact = substitute_exact(
        *inner, base, ctx.scope, ctx.sources, from.document, ctx.mode, ctx.backend, ctx.session, log, at);
    return exact ? std::optional<value>(read_literal(*exact)) : std::nullopt;
}

// A refusal is located inside the definition's own text, but the active document stays the file
// being processed: a relative path resolves when the property is read, not where it was written. A
// bare read spends no evaluation step of its own, so each level is charged one and a chain stays bounded.
name_read evaluate_level(expand_ctx &ctx, const deferred_text &deferred, std::size_t carried, log_sink &log)
{
    const scoped_exchange<std::size_t> frame(ctx.chain.frames, ctx.chain.frames + 1);
    const source_location defined = definition_at(ctx, deferred.origin);
    const resolution_level level(ctx, carried + deferred_read_cost, defined, log);
    if(!level.admitted() || !ctx.session.charge_steps(1, log, defined))
        return name_read{ std::nullopt, eval_failure_kind::exhausted };
    const deferred_origin from = ctx.deferred[deferred.origin];
    const scoped_push<std::vector<emit_origin>> defining(ctx.origins, from.origin);
    std::optional<value> bound = substitute_level(ctx, from, deferred.text, log);
    if(bound)
        return name_read{ std::move(*bound), eval_failure_kind::none };
    const bool exhausted = ctx.session.failure == eval_failure_kind::exhausted;
    return name_read{ std::nullopt, exhausted ? eval_failure_kind::exhausted : eval_failure_kind::error };
}

eval_failure_kind refuse_cycle(expand_ctx &ctx, const std::vector<resolve_step> &path,
                               std::string_view repeated)
{
    std::string message = "the value of '" + std::string(repeated) + "' depends on itself: ";
    for(const resolve_step &step : path)
    {
        const source_location at = definition_at(ctx, step.origin);
        message += step.name + " (" + at.file.generic_string() + ':' + std::to_string(at.line) + ") -> ";
    }
    message += repeated;
    fail(ctx, definition_at(ctx, path.back().origin), diagnostic_code::xacro_structural_error, message);
    return eval_failure_kind::error;
}

}

// A read outside any substitution has no reader to latch the composed cause, so this level is the
// one that records it. A level a pending demand abandoned reports nothing: its attempt is retried.
name_read report_level(expand_ctx &ctx, const deferred_text &deferred, std::size_t carried,
                       const std::optional<read_anchor> &reader, log_sink &to)
{
    deferred_level_sink level_log(to);
    const name_read answer = evaluate_level(ctx, deferred, carried, level_log);
    if(!answer.failed() || ctx.chain.demand)
        return answer;
    ctx.ok = false;
    const std::optional<source_location> read = reader ? std::optional<source_location>(reader->at) : std::nullopt;
    const std::optional<expansion_error> composed =
        level_log.report(ctx.deferred[deferred.origin].name, definition_at(ctx, deferred.origin), read);
    if(!reader && composed)
        record_terminal(ctx, *composed);
    return answer;
}

std::size_t record_origin(expand_ctx &ctx, pugi::xml_node host, const char *attribute,
                          const std::filesystem::path &document, std::string_view name)
{
    const emit_origin origin = ctx.origins.empty() ? emit_origin{ document, {} } : ctx.origins.back();
    ctx.deferred.push_back(deferred_origin{ host, attr_dom_index(host, attribute), origin, document, std::string(name) });
    return ctx.deferred.size() - 1;
}

resolver_guard::resolver_guard(expand_ctx &ctx)
    : m_ctx(ctx)
{
    chain_access::install(
        ctx.scope,
        [&ctx](const deferred_text &deferred, std::size_t carried) { return resolve_deferred(ctx, deferred, carried); },
        [&ctx](const std::vector<resolve_step> &path, std::string_view repeated) {
            return refuse_cycle(ctx, path, repeated);
        },
        [&ctx](std::size_t record) { replay(ctx, record); });
}

resolver_guard::~resolver_guard()
{
    chain_access::uninstall(m_ctx.scope);
}

}
