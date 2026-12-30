#ifndef HPP_GUARD_MEIOS_XACRO_SUBSTITUTION_DETAIL_H
#define HPP_GUARD_MEIOS_XACRO_SUBSTITUTION_DETAIL_H

#include "eval_session.h"
#include "substitution_find.h"

#include "meios/xacro/value.h"
#include "meios/xacro/eval_scope.h"
#include "meios/xacro/eval_policy.h"
#include "meios/xacro/substitution.h"
#include "meios/xacro/core_evaluator.h"
#include "meios/xacro/evaluator_handle.h"

#include "meios/diagnostic/log_sink.h"
#include "meios/diagnostic/expansion_error.h"
#include "meios/diagnostic/diagnostic_code.h"
#include "meios/diagnostic/source_location.h"

#include "meios/expected.h"

#include <pugixml.hpp>

#include <memory>
#include <string>
#include <cstddef>
#include <optional>
#include <filesystem>
#include <string_view>

namespace meios
{

class source_stack;

namespace detail
{

class document_index;

inline std::string_view trim(std::string_view text)
{
    std::size_t begin = text.find_first_not_of(" \t");
    if(begin == std::string_view::npos)
        return {};
    return text.substr(begin, text.find_last_not_of(" \t") - begin + 1);
}

// eval-python's text_evaluator has the same shape, so the injected and the always-on backend share one interface.
class core_text_evaluator
{
public:
    explicit core_text_evaluator(eval_session &load) : m_session(load) {}

    text_outcome eval_to_text(std::string_view expr, const eval_scope &scope, log_sink &log,
                              const source_location &at = {});

private:
    eval_session &m_session;
};

struct subst_ctx
{
    subst_ctx(log_sink &sink, source_stack &pkg_sources, const eval_scope &names,
              const std::filesystem::path &doc, eval_policy policy,
              const std::shared_ptr<evaluator_handle> &inject, eval_session &load,
              const source_location &anchor = {})
        : log(sink), sources(pkg_sources), scope(names), session(load), core(load), document(doc),
          at(anchor), node_anchor(anchor), mode(policy), backend(inject),
          last_kind(eval_failure_kind::none), kept_source(false), spliced_source(false), terminal(), include()
    {
    }

    log_sink &log;
    source_stack &sources;
    const eval_scope &scope;
    eval_session &session;
    core_text_evaluator core;
    const std::filesystem::path &document;
    source_location at;
    // `at`'s column may be refined to a failing token; a degrade falls back to this, never to a prior span's column.
    source_location node_anchor;
    eval_policy mode;
    std::shared_ptr<evaluator_handle> backend;
    eval_failure_kind last_kind;
    // Set once the scanned text holds the source of an expression left unevaluated.
    bool kept_source;
    // The same of the nested text scanned last, which an expression asks before it reads that text.
    bool spliced_source;
    // Only the first terminal failure is kept: a later refusal neither replaces it nor emits a second error.
    std::optional<expansion_error> terminal;
    // Forward-scan refinement inputs, empty on the public substitute() path.
    pugi::xml_node host{};
    std::shared_ptr<document_index> host_index{};
    std::optional<std::size_t> attr_index{};
    // Present only while an include filename is substituted; the find command records each package it renders.
    std::optional<include_record> include;
};

inline void record_terminal(subst_ctx &ctx, const expansion_error &cause)
{
    if(!ctx.terminal)
        ctx.terminal = cause;
}

inline void record_terminal(subst_ctx &ctx, diagnostic_code code, const std::string &message)
{
    record_terminal(ctx, expansion_error{ ctx.at, message, code, std::nullopt });
}

bool refuse_recorded(subst_ctx &ctx, const expansion_error &cause);

// A nested scan's frames, in grammar entries; so charged, nested spans keep the ninefold stack
// headroom on a 512 KiB thread that the grammar's own nesting keeps.
inline constexpr std::size_t nested_scan_cost = 4;

// The level also keeps the enclosing text's mark apart from its own: a nested scan's frame holds nothing else for it.
// A crossed ceiling is reported by the session against the real sink, so its cause is copied here for the caller.
struct span_level
{
    span_level(subst_ctx &owner, std::size_t weight)
        : ctx(owner), cost(weight), entered(owner.session.enter_span(weight, owner.log, owner.at)), around(owner.kept_source)
    {
        ctx.kept_source = false;
        if(!entered && ctx.session.terminal)
            refuse_recorded(ctx, *ctx.session.terminal);
    }

    span_level(const span_level &) = delete;

    ~span_level()
    {
        if(entered)
            ctx.session.leave_span(cost);
        ctx.spliced_source = ctx.kept_source;
        ctx.kept_source    = around;
    }

    bool admitted() const { return entered; }

private:
    subst_ctx &ctx;
    std::size_t cost;
    bool entered;
    bool around;
};

// True once it has refused, as unsupported, an expression whose text took in source a nested span left unevaluated.
bool refuse_spliced_source(subst_ctx &ctx);

std::optional<std::string> eval_expr(subst_ctx &ctx, std::string_view expression, const eval_scope &names);

// Kept out of resolve_span so the stripped view takes no slot in each nested span's frame.
std::optional<std::string> eval_stripped(subst_ctx &ctx, std::string_view expression);

std::optional<std::string> eval_command(subst_ctx &ctx, std::string_view body);

std::optional<std::string> dispatch(subst_ctx &ctx, std::string_view inner);

// The one place that decides an exact substitution, whose value keeps its type: one ${...} span with nothing beside
// it, closed where the scanner closes it.
std::optional<std::string_view> exact_expression(std::string_view raw);

// Nothing means the span failed or a lenient policy kept it verbatim, which ctx.last_kind tells apart. `base` is the
// expression's offset into the whole value, so a nested refusal names its real column.
std::optional<value> eval_exact(subst_ctx &ctx, std::string_view expr, std::size_t base);

// A span a lenient policy retained answers its source text, marked as such.
expected<value, expansion_error> substitute_exact(
    std::string_view expr, std::size_t base, const eval_scope &scope, source_stack &sources,
    const std::filesystem::path &document, eval_policy policy,
    const std::shared_ptr<evaluator_handle> &backend, eval_session &session, log_sink &log,
    const source_location &at);

// Mutually recursive with the span machinery: a command span resolves its inner text before dispatching, so `base`
// accumulates the enclosing span's offset and a nested token maps back to its real column.
bool scan(subst_ctx &ctx, std::string_view raw, std::string &out, std::size_t base);

bool expand_span(subst_ctx &ctx, std::string_view raw, std::size_t dollar, std::string &out,
                 std::size_t &cursor, std::size_t base);

struct refined_text
{
    std::string text;
    bool kept_source;

    value bound() const { return kept_source ? value::make_kept_source(text) : value{ text }; }
};

// Charges the load's own session and lets an attribute-hosted failing token refine the node anchor's column; the public
// substitute() keeps the node anchor and charges a session that lives only as long as the call.
expected<refined_text, expansion_error> substitute_refined(
    std::string_view raw, const eval_scope &scope, source_stack &sources, const std::filesystem::path &document,
    eval_policy policy, const std::shared_ptr<evaluator_handle> &backend, eval_session &session, log_sink &log,
    const source_location &at, pugi::xml_node host = {}, const std::shared_ptr<document_index> &host_index = {}, std::optional<std::size_t> attr_index = std::nullopt);

}

}

#endif
