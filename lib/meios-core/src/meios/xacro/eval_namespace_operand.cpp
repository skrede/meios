#include "lexer.h"
#include "eval_parser.h"
#include "scope_chain.h"
#include "eval_loop_binding.h"
#include "eval_truth_operand.h"
#include "eval_namespace_operand.h"

#include "meios/xacro/value.h"
#include "meios/xacro/eval_scope.h"

#include <cstddef>
#include <utility>
#include <optional>
#include <algorithm>

namespace meios::detail
{
namespace
{

constexpr token_kind operand_ends[] = {token_kind::end,    token_kind::kw_and,   token_kind::kw_or, token_kind::kw_if, token_kind::kw_else,
                                       token_kind::rparen, token_kind::rbracket, token_kind::comma, token_kind::colon, token_kind::kw_for};

struct comparand
{
    value held;
    std::optional<std::size_t> table;
};

bool equality_or_order(token_kind kind)
{
    return kind == token_kind::equal_equal || kind == token_kind::not_equal || kind == token_kind::less
        || kind == token_kind::less_equal || kind == token_kind::greater || kind == token_kind::greater_equal;
}

std::optional<std::size_t> comparand_table(const parser &p, std::size_t at)
{
    const std::size_t end   = run_end(p, at);
    const token_kind before = at > 0 ? p.tokens[at - 1].kind : token_kind::end;
    const token_kind after  = p.tokens[end].kind;
    if(end == at || before == token_kind::kw_is || !(equality_or_order(after) || (equality_or_order(before) && ends_operand(after))))
        return std::nullopt;
    const std::optional<namespace_run> run = namespace_run_at(p, at, end);
    return run ? run->table : std::nullopt;
}

// `before` is the operator the operand follows, or the end token at a chain's start.
comparand read_comparand(parser &p, token_kind before)
{
    const std::optional<std::size_t> table = before == token_kind::kw_is ? std::nullopt : comparand_table(p, p.pos);
    if(!table)
        return comparand{ parse_binary(p), std::nullopt };
    p.pos = run_end(p, p.pos);
    return comparand{ value{}, table };
}

// xacro's namespace is a dict of the names it binds, so two are equal when they bind equal names;
// that is answered here only where no bound value needs comparing.
bool namespace_equal(parser &p, const comparand &a, const comparand &b)
{
    if(!a.table || !b.table)
    {
        if((a.table ? b.held : a.held).kind() == value_kind::mapping)
            p.fail_unsupported("comparing an include namespace with a mapping by the names they bind");
        return false;
    }
    if(*a.table == *b.table)
        return true;
    const bool binds = chain_access::holds_names(p.scope, *a.table);
    if(binds != chain_access::holds_names(p.scope, *b.table))
        return false;
    if(binds)
        p.fail_unsupported("comparing two include namespaces by the names they bind");
    return !binds;
}

bool namespace_link(parser &p, token_kind op, const comparand &a, const comparand &b)
{
    if(op != token_kind::equal_equal && op != token_kind::not_equal)
    {
        p.fail("ordering comparison against an include namespace");
        return false;
    }
    return namespace_equal(p, a, b) == (op == token_kind::equal_equal);
}

// A chain stops comparing once a link is false, though every operand after it is still read.
value links(parser &p, bool result, comparand left)
{
    while(is_comparison(p.peek().kind))
    {
        const token_kind op = p.peek().kind;
        ++p.pos;
        const bool negated = op == token_kind::kw_is && p.accept(token_kind::kw_not);
        comparand right    = read_comparand(p, op);
        if(result)
            result = left.table || right.table ? namespace_link(p, op, left, right) : compare_link(p, op, negated, left.held, right.held);
        left = std::move(right);
    }
    return value{ result };
}

}

bool ends_operand(token_kind kind)
{
    return std::ranges::find(operand_ends, kind) != std::ranges::end(operand_ends);
}

std::size_t run_end(const parser &p, std::size_t at)
{
    if(p.tokens[at].kind != token_kind::name)
        return at;
    std::size_t end = at + 1;
    while(p.tokens[end].kind == token_kind::dot && p.tokens[end + 1].kind == token_kind::name)
        end += 2;
    return end;
}

// Each name after the first is looked up in the namespace before it, as a dotted read walks it.
std::optional<namespace_run> namespace_run_at(const parser &p, std::size_t at, std::size_t end)
{
    if(loop_binds(p, name_of(p.tokens[at])))
        return std::nullopt;
    std::optional<std::size_t> table = chain_access::cursor(p.scope);
    for(std::size_t name = at; table && name < end; name += 2)
        table = chain_access::namespace_table(p.scope, *table, name_of(p.tokens[name]));
    if(table)
        return namespace_run{ table, end };
    if(end == at + 1 && namespace_truth(p.scope, name_of(p.tokens[at])))
        return namespace_run{ std::nullopt, end };
    return std::nullopt;
}

bool run_truth(const eval_scope &scope, const namespace_run &run)
{
    return !run.table || chain_access::holds_names(scope, *run.table);
}

bool namespace_joint(parser &p, token_kind joint, value &operand)
{
    const std::size_t end = run_end(p, p.pos);
    if(end == p.pos || p.tokens[end].kind != joint)
        return false;
    const std::optional<namespace_run> run = namespace_run_at(p, p.pos, end);
    const bool continues                   = joint == token_kind::kw_and;
    if(!run || run_truth(p.scope, *run) != continues)
        return false;
    operand = value{ continues };
    p.pos   = end;
    return true;
}

bool namespace_comparand_at(const parser &p, std::size_t at)
{
    return comparand_table(p, at).has_value();
}

value namespace_comparison(parser &p)
{
    return links(p, true, read_comparand(p, token_kind::end));
}

value namespace_comparison(parser &p, bool earlier, const value &left)
{
    return links(p, earlier, comparand{ left, std::nullopt });
}

}
