#include "expand_context.h"

#include "meios/detail/document_index.h"

#include "meios/diagnostic/level.h"

#include <pugixml.hpp>

#include <string>
#include <memory>
#include <utility>
#include <algorithm>
#include <filesystem>
#include <string_view>

namespace meios::detail
{

terminal_latch::terminal_latch(log_sink &inner)
    : m_inner(inner), m_first()
{
}

void terminal_latch::log(level lvl, const std::string &message)
{
    m_inner.log(lvl, message);
}

void terminal_latch::log(level lvl, const source_location &where, const std::string &message)
{
    m_inner.log(lvl, where, message);
}

void terminal_latch::log(level lvl, diagnostic_code code, const source_location &where,
                         const std::string &message)
{
    latch(lvl, where, code, message, std::nullopt);
    m_inner.log(lvl, code, where, message);
}

void terminal_latch::log(level lvl, diagnostic_code code, const source_location &where,
                         const operation_failure &cause, const std::string &message)
{
    latch(lvl, where, code, message, cause);
    m_inner.log(lvl, code, where, cause, message);
}

void terminal_latch::latch(level lvl, const source_location &where, diagnostic_code code,
                           const std::string &message, std::optional<operation_failure> cause)
{
    if(lvl != level::error || m_first)
        return;
    m_first = expansion_error{ where, message, code, std::move(cause) };
}

expand_ctx::expand_ctx(eval_scope &s, source_stack &src, const expansion_limits &lim, const include_options &inc,
                       const std::vector<std::filesystem::path> &roots, eval_policy policy,
                       const std::shared_ptr<evaluator_handle> &inject, log_sink &lg)
    : scope(s), sources(src), limits(lim), includes(inc), package_roots(roots), admitted(), eval_limits(), session(eval_limits), observer(lg),
      log(observer), mode(policy), backend(inject), counters(), depth(0), macros(), blocks(),
      include_stack(), served(), optional_include(false), lift_onto(), kept(), kept_written(0), kept_ids(0), marked(), marked_under(0), declared(), emitting(), placed(), owned(), owned_text(), origins(), writers(), insert_site(), deferred(),
      terminal(), ok(true), chain()
{
}

void record_terminal(expand_ctx &ctx, const source_location &loc, diagnostic_code code,
                     const std::string &message)
{
    if(!ctx.terminal)
        ctx.terminal = expansion_error{ loc, message, code, std::nullopt };
}

void record_terminal(expand_ctx &ctx, const expansion_error &cause)
{
    if(!ctx.terminal)
        ctx.terminal = cause;
}

expansion_error terminal_of(const expand_ctx &ctx, const std::filesystem::path &document)
{
    if(ctx.observer.first())
        return *ctx.observer.first();
    if(ctx.terminal)
        return *ctx.terminal;
    return expansion_error{ source_location{ document, 0, 0 }, "xacro expansion failed",
                            diagnostic_code::xacro_structural_error, std::nullopt };
}

namespace
{

std::string crossed(std::string_view axis, std::size_t ceiling, std::string_view unit)
{
    return "expansion budget exceeded: " + std::string(axis) + " limit of "
         + std::to_string(ceiling) + ' ' + std::string(unit) + " reached";
}

}

bool expand_ctx::charge_work(pugi::xml_node in)
{
    if(!ok)
        return false;
    if(++counters.work > limits.work)
        return fail(*this, in, diagnostic_code::expansion_budget_exceeded,
                    crossed("work", limits.work, "units"));
    return true;
}

bool expand_ctx::charge_output(pugi::xml_node in)
{
    if(!ok)
        return false;
    if(++counters.output_nodes > limits.output_nodes)
        return fail(*this, in, diagnostic_code::expansion_budget_exceeded,
                    crossed("output-node", limits.output_nodes, "nodes"));
    return true;
}

// The level is taken before it is admitted and given back by the guard either way, so the
// entry that crosses the ceiling unwinds through the same path as one that does not.
bool expand_ctx::enter_node(pugi::xml_node in)
{
    ++depth;
    if(!ok)
        return false;
    if(depth > limits.depth)
        return fail(*this, in, diagnostic_code::expansion_budget_exceeded,
                    crossed("expansion-depth", limits.depth, "levels"));
    counters.depth = std::max(counters.depth, depth);
    return true;
}

void expand_ctx::leave_node()
{
    --depth;
}

depth_guard::depth_guard(expand_ctx &ctx, pugi::xml_node in)
    : m_ctx(ctx), m_admitted(ctx.enter_node(in))
{
}

depth_guard::~depth_guard()
{
    m_ctx.leave_node();
}

pugi::xml_document &expand_ctx::park()
{
    owned.push_back(std::make_unique<pugi::xml_document>());
    return *owned.back();
}

bool fail(expand_ctx &ctx, const source_location &loc, diagnostic_code code,
          const std::string &message)
{
    record_terminal(ctx, loc, code, message);
    ctx.log.log(level::error, code, loc, message);
    ctx.ok = false;
    return false;
}

bool fail(expand_ctx &ctx, pugi::xml_node in, diagnostic_code code, const std::string &message)
{
    return fail(ctx, locate(ctx, in), code, message);
}

bool fail(expand_ctx &ctx, const source_location &loc, diagnostic_code code,
          const operation_failure &cause, const std::string &message)
{
    if(!ctx.terminal)
        ctx.terminal = expansion_error{ loc, message, code, cause };
    ctx.log.log(level::error, code, loc, cause, message);
    ctx.ok = false;
    return false;
}

// With no origin on the stack, or a node pugixml gave no buffer offset, falls back to the insertion a block is walked
// again for, and else to the document at 0:0, never to a code-less, locationless record.
source_location locate(const expand_ctx &ctx, pugi::xml_node in)
{
    if(in.offset_debug() < 0 && ctx.insert_site)
        return *ctx.insert_site;
    if(ctx.origins.empty() || !ctx.origins.back().index || in.offset_debug() < 0)
        return source_location{ ctx.origins.empty() ? std::filesystem::path{} : ctx.origins.back().path,
                                0, 0 };
    return ctx.origins.back().index->node(in, ctx.origins.back().path);
}

}
