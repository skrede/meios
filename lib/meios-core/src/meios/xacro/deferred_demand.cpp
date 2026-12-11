#include "scope_chain.h"
#include "eval_session.h"
#include "deferred_read.h"
#include "expand_context.h"
#include "deferred_demand.h"
#include "attempt_snapshot.h"
#include "deferred_message.h"

#include "meios/xacro/eval_failure_kind.h"

#include "meios/xacro/detail/scope_entry.h"
#include "meios/xacro/detail/scoped_exchange.h"
#include "meios/xacro/detail/deferred_resolver.h"

#include "meios/diagnostic/level.h"
#include "meios/diagnostic/log_sink.h"

#include <vector>
#include <cstddef>
#include <utility>
#include <optional>

namespace meios::detail
{

namespace
{

name_read abandoned()
{
    return name_read{ std::nullopt, eval_failure_kind::error, std::nullopt };
}

log_sink &destination(expand_ctx &ctx, const std::optional<read_anchor> &reader)
{
    return reader ? reader->sink.get() : ctx.log;
}

bool past_threshold(const expand_ctx &ctx, std::size_t carried)
{
    return ctx.session.span_depth + carried + deferred_read_cost > ctx.session.limits.expression_depth / 2;
}

name_read demand(expand_ctx &ctx, const read_anchor &reader)
{
    deferred_resolver &resolver = chain_access::resolver(ctx.scope);
    const std::vector<resolve_step> &path = resolver.path();
    const std::ptrdiff_t from = static_cast<std::ptrdiff_t>(ctx.chain.base);
    if(!ctx.chain.demand)
        ctx.chain.demand = chain_demand{ path.back().table, path.back().name,
                                         std::vector<resolve_step>(path.begin() + from, path.end() - 1), reader.at };
    resolver.set_demanding(true);
    return abandoned();
}

chain_demand take_demand(expand_ctx &ctx)
{
    chain_demand taken = std::move(*ctx.chain.demand);
    ctx.chain.demand.reset();
    chain_access::resolver(ctx.scope).set_demanding(false);
    return taken;
}

// The attempt starts below its own property's step, so a demand carries that step too.
name_read attempt(expand_ctx &ctx, const deferred_text &deferred, std::size_t carried, const std::optional<read_anchor> &reader)
{
    const attempt_snapshot before(ctx);
    deferred_resolver &resolver = chain_access::resolver(ctx.scope);
    record_buffer buffer;
    ctx.chain.base = resolver.path().size() - 1;
    resolver.begin_attempt();
    const name_read answer = report_level(ctx, deferred, carried, reader, buffer);
    resolver.end_attempt(ctx.chain.demand.has_value());
    if(ctx.chain.demand)
        before.restore(ctx);
    else
        for(const held_record &record : buffer.records())
            emit_record(destination(ctx, reader), record);
    return answer;
}

void keep_records(expand_ctx &ctx, const chain_demand &item, const record_buffer &capture, log_sink &dest, bool holding)
{
    std::optional<std::size_t> held;
    for(const held_record &record : capture.records())
    {
        if(record.lvl != level::error || !holding)
            emit_record(dest, record);
        else if(!held)
        {
            ctx.chain.records.push_back(record);
            held = ctx.chain.records.size() - 1;
        }
    }
    if(held)
        chain_access::hold_record(ctx.scope, item.table, item.name, *held);
}

// An exhausted load refuses every level a retry would enter, so its refusal is reported at once, composed as far as
// the demanded property, rather than held for a retry to compose.
void resolve_item(expand_ctx &ctx, const chain_demand &item, std::size_t carried, log_sink &dest)
{
    record_buffer capture;
    name_read answer = abandoned();
    {
        const anchor_guard anchored(ctx.session, item.read_at, capture);
        answer = chain_access::read_at(ctx.scope, item.table, item.name, carried);
    }
    if(!ctx.chain.demand)
        keep_records(ctx, item, capture, dest, answer.failed() && ctx.session.failure != eval_failure_kind::exhausted);
}

// Each demand extends the resolve path by the steps that led to it, and its resolution shortens the path again.
void drain(expand_ctx &ctx, std::size_t carried, log_sink &dest)
{
    std::vector<resolve_step> &path = chain_access::resolver(ctx.scope).path();
    const scoped_exchange<std::vector<resolve_step>> logical(path, std::vector<resolve_step>(path.begin(), path.end() - 1));
    std::vector<chain_demand> work;
    while(ctx.chain.demand)
    {
        work.push_back(take_demand(ctx));
        path.insert(path.end(), work.back().steps.begin(), work.back().steps.end());
        resolve_item(ctx, work.back(), carried, dest);
        while(!ctx.chain.demand && !work.empty())
        {
            path.resize(path.size() - work.back().steps.size());
            work.pop_back();
            if(!work.empty())
                resolve_item(ctx, work.back(), carried, dest);
        }
    }
}

// Pattern: a demand-driven trampoline. Past half the depth ceiling a read records the property it needs and abandons
// the attempt; the outermost read resolves each demand at shallow depth, where it is memoized, and retries.
name_read outermost(expand_ctx &ctx, const deferred_text &deferred, std::size_t carried, const std::optional<read_anchor> &reader)
{
    const scoped_exchange<bool> looping(ctx.chain.in_loop, true);
    name_read answer = attempt(ctx, deferred, carried, reader);
    while(ctx.chain.demand)
    {
        drain(ctx, carried, destination(ctx, reader));
        answer = attempt(ctx, deferred, carried, reader);
    }
    return answer;
}

}

chain_state::chain_state()
        : in_loop(false)
        , base(0)
        , frames(0)
        , records()
        , demand()
{
}

name_read resolve_deferred(expand_ctx &ctx, const deferred_text &deferred, std::size_t carried)
{
    const std::optional<read_anchor> reader = ctx.session.reading();
    if(ctx.chain.frames > 0 && reader && past_threshold(ctx, carried))
        return demand(ctx, *reader);
    if(ctx.chain.frames > 0)
        return report_level(ctx, deferred, carried, reader, destination(ctx, reader));
    if(ctx.chain.in_loop)
        return attempt(ctx, deferred, carried, reader);
    return outermost(ctx, deferred, carried, reader);
}

void replay(expand_ctx &ctx, std::size_t record)
{
    emit_record(destination(ctx, ctx.session.reading()), ctx.chain.records[record]);
}

}
