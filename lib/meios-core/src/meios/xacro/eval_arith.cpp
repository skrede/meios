#include "lexer.h"
#include "eval_list.h"
#include "eval_parser.h"
#include "eval_list_ops.h"
#include "eval_string_ops.h"
#include "eval_numeric_ops.h"
#include "eval_atom_message.h"
#include "eval_format_arguments.h"

#include "meios/xacro/value.h"

#include "meios/diagnostic/level.h"
#include "meios/diagnostic/log_sink.h"
#include "meios/diagnostic/diagnostic_code.h"

#include <string>

namespace meios::detail
{

value parser::fail(const std::string &message, diagnostic_code code)
{
    if(ok) { log.log(level::error, code, anchor, message); failure = eval_failure_kind::error; }
    ok = false;
    return value{};
}

value parser::fail_unsupported(const std::string &message)
{
    if(ok)
    {
        log.log(level::error, diagnostic_code::unsupported_expression, anchor, message);
        failure = eval_failure_kind::unsupported;
    }
    ok = false;
    return value{};
}

value parser::fail_reported(eval_failure_kind kind)
{
    if(ok) failure = kind;
    ok = false;
    return value{};
}

bool parser::refuse_exhausted()
{
    if(ok) failure = eval_failure_kind::exhausted;
    ok = false;
    return false;
}

bool parser::enter_level()
{
    if(!session.charge_steps(1, log, anchor)) return refuse_exhausted();
    if(!session.admits_expression_depth(session.span_depth + nesting + 1, log, anchor)) return refuse_exhausted();
    ++nesting;
    return true;
}

namespace
{

value multiply(parser &p, const value &a, const value &b)
{
    if(a.kind() == value_kind::string || b.kind() == value_kind::string)
        return repeat_text(p, a, b);
    if(a.kind() == value_kind::sequence || b.kind() == value_kind::sequence)
        return repeat_list(p, a, b);
    return add_sub_mul(p, a, b, token_kind::star);
}

// Apart from the functions that nest, where an unoptimized build would keep the message's temporaries at every level.
value refuse_atom(parser &p, const token &here)
{
    return p.fail_unsupported(unsupported_message(here.text));
}

value list_or_refusal(parser &p, const token &here)
{
    if(p.at(token_kind::lbracket))
        return parse_list(p);
    return refuse_atom(p, here);
}

}

value parse_atom(parser &p)
{
    const level_guard level(p);
    if(!level.admitted()) return value{};
    const token &here = p.peek();
    if(p.accept(token_kind::number))   return here.leaf;
    if(p.accept(token_kind::string))   return here.leaf;
    if(p.accept(token_kind::kw_true))  return value{ true };
    if(p.accept(token_kind::kw_false)) return value{ false };
    if(p.accept(token_kind::kw_none))  return value{};
    if(p.at(token_kind::lparen))       return parse_parenthesized(p);
    if(p.at(token_kind::name)) return parse_name(p);
    if(p.at(token_kind::error)) return p.fail(lexical_message(here.text));
    return list_or_refusal(p, here);
}

value parse_power(parser &p)
{
    const level_guard level(p);
    if(!level.admitted()) return value{};
    value base = parse_postfix(p);
    if(p.accept(token_kind::star_star)) return power(p, base, parse_unary(p));
    return base;
}

value parse_unary(parser &p)
{
    const level_guard level(p);
    if(!level.admitted()) return value{};
    if(p.accept(token_kind::minus)) return negate(p, parse_unary(p));
    if(p.accept(token_kind::plus))  return unary_pos(p, parse_unary(p));
    return parse_power(p);
}

namespace
{

value apply_mul(parser &p, value left)
{
    for(;;)
    {
        token_kind op = p.peek().kind;
        if(op == token_kind::star)              { ++p.pos; left = multiply(p, left, parse_unary(p)); }
        else if(op == token_kind::slash)        { ++p.pos; left = divide(p, left, parse_unary(p)); }
        else if(op == token_kind::slash_slash)  { ++p.pos; left = floor_divide(p, left, parse_unary(p)); }
        else if(op == token_kind::percent)      { ++p.pos; left = parse_percent_operand(p, left); }
        else break;
    }
    return left;
}

}

value parse_mul(parser &p)
{
    const level_guard level(p);
    if(!level.admitted()) return value{};
    return apply_mul(p, parse_unary(p));
}

value parse_add(parser &p)
{
    const level_guard level(p);
    if(!level.admitted()) return value{};
    value left = parse_mul(p);
    for(;;)
    {
        token_kind op = p.peek().kind;
        if(op != token_kind::plus && op != token_kind::minus) break;
        ++p.pos;
        left = add_sub_mul(p, left, parse_mul(p), op);
    }
    return left;
}

}
