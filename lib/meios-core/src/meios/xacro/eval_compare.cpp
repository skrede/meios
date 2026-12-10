#include "lexer.h"
#include "eval_parser.h"
#include "numeric_order.h"
#include "eval_membership.h"
#include "eval_string_ops.h"
#include "eval_numeric_ops.h"

#include "meios/xacro/value.h"

#include <string>
#include <compare>
#include <utility>
#include <optional>

namespace meios::detail
{
namespace
{

bool is_comparison(token_kind k)
{
    return k == token_kind::less || k == token_kind::less_equal || k == token_kind::greater
        || k == token_kind::greater_equal || k == token_kind::equal_equal
        || k == token_kind::not_equal || k == token_kind::kw_is;
}

bool holds(token_kind op, std::partial_ordering order)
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

bool compare_numbers(parser &p, token_kind op, const value &a, const value &b)
{
    const std::optional<std::partial_ordering> order = numeric_order(a, b);
    if(!order)
    {
        need_double(p, is_number(a) ? b : a);
        return false;
    }
    return holds(op, *order);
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
        p.fail_unsupported("ordering comparison against a string — use eval-python");
        return false;
    }
    return holds(op, *order);
}

bool compare_pair(parser &p, token_kind op, const value &a, const value &b)
{
    if(a.kind() == value_kind::null || b.kind() == value_kind::null)
        return compare_null(p, op, a, b);
    if(a.kind() == value_kind::string || b.kind() == value_kind::string)
        return compare_text(p, op, a, b);
    return compare_numbers(p, op, a, b);
}

// A chain stops comparing once a link is false, though every operand after it is still read.
bool compare_step(parser &p, bool earlier, const value &left, value &right)
{
    const token_kind op = p.peek().kind;
    ++p.pos;
    const bool negated = op == token_kind::kw_is && p.accept(token_kind::kw_not);
    right = parse_add(p);
    if(!earlier)
        return false;
    if(op == token_kind::kw_is)
        return identical(p, negated, left, right);
    return compare_pair(p, op, left, right);
}

}

value parse_comparison(parser &p)
{
    const level_guard level(p);
    if(!level.admitted())
        return value{};
    value left = parse_add(p);
    if(!is_comparison(p.peek().kind))
        return left;
    bool result = true;
    while(is_comparison(p.peek().kind))
    {
        value right;
        result = compare_step(p, result, left, right);
        left = std::move(right);
    }
    return value{ result };
}

}
