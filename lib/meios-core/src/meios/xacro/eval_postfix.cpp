#include "lexer.h"
#include "eval_slice.h"
#include "eval_parser.h"

#include "meios/xacro/value.h"

namespace meios::detail
{

namespace
{

value apply_postfix(parser &p, value base)
{
    while(p.ok)
    {
        if(p.accept(token_kind::dot))
        {
            base = parse_member(p, base);
            continue;
        }
        if(!p.accept(token_kind::lbracket))
            break;
        base = subscripted(p, base);
    }
    return base;
}

}

// An unoptimized build keeps a slot for every local and temporary for the whole frame, so each
// level holds only its operand across the recursion and leaves the rest to a helper.
value parse_postfix(parser &p)
{
    const level_guard level(p);
    if(!level.admitted())
        return value{};
    return apply_postfix(p, parse_atom(p));
}

}
