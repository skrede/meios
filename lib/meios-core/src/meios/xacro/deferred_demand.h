#ifndef HPP_GUARD_MEIOS_XACRO_DEFERRED_DEMAND_H
#define HPP_GUARD_MEIOS_XACRO_DEFERRED_DEMAND_H

#include "deferred_message.h"

#include "meios/xacro/detail/scope_entry.h"
#include "meios/xacro/detail/deferred_resolver.h"

#include "meios/diagnostic/source_location.h"

#include <string>
#include <vector>
#include <cstddef>
#include <optional>

namespace meios::detail
{

struct expand_ctx;

// The property an abandoned attempt needs, and the steps that led to it from where the attempt began,
// so a cycle through it is still seen whole when it is resolved at shallow depth.
struct chain_demand
{
    std::size_t table;
    std::string name;
    std::vector<resolve_step> steps;
    source_location read_at;
};

// A refusal resolved on demand is held in the records, by index, until the read that demanded it
// composes it.
struct chain_state
{
    chain_state();

    bool in_loop;
    std::size_t base;
    std::size_t frames;
    std::vector<held_record> records;
    std::optional<chain_demand> demand;
};

name_read resolve_deferred(expand_ctx &ctx, const deferred_text &deferred, std::size_t carried);

void replay(expand_ctx &ctx, std::size_t record);

}

#endif
