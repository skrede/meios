#include "lexer.h"
#include "eval_parser.h"
#include "eval_equality.h"
#include "numeric_order.h"
#include "eval_keys_view.h"
#include "eval_membership.h"
#include "eval_string_ops.h"
#include "eval_numeric_ops.h"
#include "eval_timestamp_use.h"
#include "eval_namespace_operand.h"

#include "meios/xacro/value.h"

#include <string>
#include <compare>
#include <utility>
#include <optional>

namespace meios::detail
{

bool comparison_holds(token_kind op, std::partial_ordering order)
{
    switch(op)
    {
        case token_kind::less:          return order <  0;
        case token_kind::less_equal:    return order <= 0;
        case token_kind::greater:       return order >  0;
        case token_kind::greater_equal: return order >= 0;
        case token_kind::equal_equal:   return order == 0;
        case token_kind::not_equal:     return order != 0;
        default:                        return false;
    }
}

namespace
{

bool compare_numbers(parser &p, token_kind op, const value &a, const value &b)
{
    const std::optional<std::partial_ordering> order = numeric_order(a, b);
    if(!order)
    {
        need_double(p, is_number(a) ? b : a);
        return false;
    }
    return comparison_holds(op, *order);
}

// A string is equal only to another string's text and orders only against another string:
// coercing one to a number is how a description quietly means something other than it says.
bool compare_text(parser &p, token_kind op, const value &a, const value &b)
{
    if(op == token_kind::equal_equal || op == token_kind::not_equal)
    {
        const bool same = a.kind() == b.kind() && a.text() == b.text();
        return op == token_kind::equal_equal ? same : !same;
    }
    const std::optional<std::strong_ordering> order = text_order(a, b);
    if(!order)
    {
        p.fail("ordering comparison against a string");
        return false;
    }
    return comparison_holds(op, *order);
}

// Python orders two lists element by element and two keys views as sets, and raises a type error for every other pair that
// holds a container.
void refuse_container_order(parser &p, const value &a, const value &b)
{
    if(a.kind() != b.kind() || a.is_keys_view() != b.is_keys_view())
        p.fail("no order between " + named_kind(a) + " and " + named_kind(b));
    else if(a.kind() == value_kind::mapping)
        p.fail("no order between two mappings");
    else if(a.is_keys_view())
        p.fail_unsupported("the order of two results of keys() — use eval-python");
    else
        p.fail_unsupported("the order of two lists — use eval-python");
}

bool compare_containers(parser &p, token_kind op, const value &a, const value &b)
{
    if(op != token_kind::equal_equal && op != token_kind::not_equal)
    {
        refuse_container_order(p, a, b);
        return false;
    }
    const bool same = python_equal(p, a, b);
    return p.ok && same == (op == token_kind::equal_equal);
}

bool compare_pair(parser &p, token_kind op, const value &a, const value &b)
{
    if(a.kind() == value_kind::timestamp || b.kind() == value_kind::timestamp)
        return compare_timestamps(p, op, a, b);
    if(a.is_keys_view() || b.is_keys_view())
        return compare_containers(p, op, a, b);
    if(a.kind() == value_kind::null || b.kind() == value_kind::null)
        return compare_null(p, op, a, b);
    if(a.kind() == value_kind::string || b.kind() == value_kind::string)
        return compare_text(p, op, a, b);
    if(holds_container(a) || holds_container(b))
        return compare_containers(p, op, a, b);
    return compare_numbers(p, op, a, b);
}

// A chain stops comparing once a link is false, though every operand after it is still read.
bool compare_step(parser &p, bool earlier, const value &left, value &right)
{
    const token_kind op = p.peek().kind;
    ++p.pos;
    const bool negated = op == token_kind::kw_is && p.accept(token_kind::kw_not);
    right = parse_binary(p);
    return earlier && compare_link(p, op, negated, left, right);
}

}

bool is_comparison(token_kind kind)
{
    return kind == token_kind::less || kind == token_kind::less_equal || kind == token_kind::greater
        || kind == token_kind::greater_equal || kind == token_kind::equal_equal
        || kind == token_kind::not_equal || kind == token_kind::kw_is;
}

bool compare_link(parser &p, token_kind op, bool negated, const value &left, const value &right)
{
    if(op == token_kind::kw_is)
        return identical(p, negated, left, right);
    return compare_pair(p, op, left, right);
}

value parse_comparison(parser &p)
{
    const level_guard level(p);
    if(!level.admitted())
        return value{};
    if(namespace_comparand_at(p, p.pos))
        return namespace_comparison(p);
    value left = parse_binary(p);
    if(!is_comparison(p.peek().kind))
        return left;
    bool result = true;
    while(is_comparison(p.peek().kind))
    {
        if(namespace_comparand_at(p, p.pos + 1))
            return namespace_comparison(p, result, left);
        value right;
        result = compare_step(p, result, left, right);
        left = std::move(right);
    }
    return value{ result };
}

}
