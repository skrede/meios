#include "lexer.h"
#include "eval_parser.h"
#include "eval_numeric_ops.h"
#include "eval_loop_binding.h"

#include "meios/xacro/value.h"

#include <string>
#include <string_view>

namespace meios::detail
{
namespace
{

const loop_binding &innermost(const parser &p, std::string_view name)
{
    const loop_binding *one = p.loops;
    while(one->name != name)
        one = one->outer;
    return *one;
}

value refuse_loop_call(parser &p, std::string_view name)
{
    return p.fail("'" + std::string(name) + "' is bound to a value here, which is not a function to call");
}

}

open_loop::open_loop(parser &owner, std::string_view name)
    : m_parser(owner), m_binding{name, value{}, owner.loops}
{
    m_parser.loops = &m_binding;
}

open_loop::~open_loop()
{
    m_parser.loops = m_binding.outer;
}

bool loop_binds(const parser &p, std::string_view name)
{
    for(const loop_binding *one = p.loops; one != nullptr; one = one->outer)
        if(one->name == name)
            return true;
    return false;
}

value read_loop(parser &p, std::string_view name)
{
    if(p.at(token_kind::lparen))
        return refuse_loop_call(p, name);
    return read_copy(p, innermost(p, name).item);
}

value read_loop_member(parser &p, std::string_view name, std::string_view member)
{
    return member_of(p, innermost(p, name).item, member);
}

}
