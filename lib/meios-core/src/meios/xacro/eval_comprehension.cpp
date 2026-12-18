#include "lexer.h"
#include "eval_parser.h"
#include "eval_builtins.h"
#include "eval_keys_view.h"
#include "weighted_level.h"
#include "eval_numeric_ops.h"
#include "eval_atom_message.h"
#include "eval_loop_binding.h"
#include "eval_comprehension.h"
#include "eval_timestamp_use.h"
#include "eval_truth_operand.h"
#include "eval_namespace_operand.h"

#include "meios/xacro/value.h"

#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <optional>
#include <algorithm>
#include <string_view>

namespace meios::detail
{
namespace
{

// Charged beside the level of its bracket and measured: comprehensions nested to the depth ceiling keep the ninefold
// stack headroom on a 512 KiB thread.
constexpr std::size_t comprehension_level_cost = 3;

// Positions rather than a tree: the element stands before the `for` and both it and the conditions are read again for
// each item, `reread` bytes of source at a time.
struct loop_text
{
    std::string_view name;
    std::size_t element;
    std::size_t conditions;
    std::size_t closing;
    std::uint64_t reread;
};

value visited(parser &p, const value &iterable)
{
    if(!p.ok || iterable.kind() == value_kind::sequence)
        return iterable;
    if(iterable.kind() == value_kind::mapping || iterable.kind() == value_kind::string)
        return list_of(p, iterable);
    if(iterable.kind() == value_kind::timestamp)
        return refuse_timestamp_misuse(p, "iteration over");
    return p.fail("a comprehension runs over the characters of text or the elements of a collection, not " + named_kind(iterable));
}

std::string unclosed_message(const parser &p)
{
    const auto fault = std::ranges::find(p.tokens, token_kind::error, &token::kind);
    return fault == p.tokens.end() ? "expected ']' to close the comprehension" : lexical_message(fault->text);
}

bool ends_clause(parser &p)
{
    const bool ended = p.at(token_kind::kw_if) || p.at(token_kind::rbracket);
    if(p.ok && !(ended && p.tokens[p.spans.group_end(p.pos)].kind == token_kind::rbracket))
        p.fail(unclosed_message(p));
    return p.ok;
}

// A namespace that is the whole condition has a truth and no value.
std::optional<bool> namespace_condition(parser &p)
{
    const token_kind after = p.tokens[run_end(p, p.pos)].kind;
    return after == token_kind::kw_if || after == token_kind::rbracket ? truth_operand(p) : std::nullopt;
}

bool holds(parser &p)
{
    if(const std::optional<bool> bare = namespace_condition(p))
        return *bare;
    const value condition = parse_or(p);
    return ends_clause(p) && need_truth(p, condition);
}

bool every_condition_holds(parser &p)
{
    while(p.accept(token_kind::kw_if))
        if(!holds(p))
            return false;
    return p.ok;
}

bool admits_visit(parser &p, const loop_text &loop, const value &item)
{
    if(!p.session.charge_steps(1, p.log, p.anchor))
        return p.refuse_exhausted();
    return admits_reading_of(p, loop.reread + stored_bytes(item));
}

void keep(parser &p, std::vector<value> &kept, value &&item)
{
    if(p.ok && !p.at(token_kind::kw_for))
        p.fail("expected 'for' after the element of the comprehension");
    if(p.ok && admits_stored_bytes(p, item) && admits_container_of(p, item))
        kept.push_back(std::move(item));
}

void visit(parser &p, const loop_text &loop, std::vector<value> &kept)
{
    p.pos = loop.conditions;
    if(!every_condition_holds(p) || !admits_element(p))
        return;
    p.pos = loop.element;
    keep(p, kept, parse_ternary(p));
}

value kept_items(parser &p, const loop_text &loop, const value &items)
{
    std::vector<value> kept;
    open_loop binding(p, loop.name);
    for(std::size_t at = 0; p.ok && at < items.size(); ++at)
    {
        binding.bind(*items.at(at));
        if(admits_visit(p, loop, p.loops->item))
            visit(p, loop, kept);
    }
    if(!p.ok)
        return value{};
    p.pos = loop.closing + 1;
    p.exercised(evaluator_construct::list_comprehension);
    return value::make_sequence(std::move(kept));
}

loop_text text_of(const parser &p, std::size_t element)
{
    const std::size_t closing = p.spans.group_end(p.pos);
    const char *const first   = p.tokens[element].text.data();
    const std::ptrdiff_t read = p.tokens[closing].text.data() - first;
    return loop_text{name_of(p.tokens[p.spans.group_end(element) + 1]), element, p.pos, closing, static_cast<std::uint64_t>(read)};
}

}

bool opens_comprehension(const parser &p)
{
    return p.tokens[p.spans.group_end(p.pos)].kind == token_kind::kw_for;
}

value parse_comprehension(parser &p)
{
    const weighted_level_guard levels(p, comprehension_level_cost);
    if(!levels.admitted())
        return value{};
    const std::size_t element = p.pos;
    // Past the `for`, the loop variable and the `in`, which the scan ahead of evaluation has seen in this order.
    p.pos = p.spans.group_end(element) + 3;
    const value items = visited(p, parse_or(p));
    return ends_clause(p) ? kept_items(p, text_of(p, element), items) : value{};
}

}
