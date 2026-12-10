#ifndef HPP_GUARD_MEIOS_XACRO_EVAL_CONSTANTS_H
#define HPP_GUARD_MEIOS_XACRO_EVAL_CONSTANTS_H

#include "eval_parser.h"
#include "eval_math_result.h"

#include "meios/xacro/value.h"

#include <string_view>

namespace meios::detail
{

math_fn unary_math_fn(std::string_view name);

value unbound_name(parser &p, std::string_view name);

value unbound_member(parser &p, std::string_view name);

// Reads head.member, the member already taken, for a head naming one of xacro's two global namespaces.
value global_head_member(parser &p, std::string_view head, std::string_view member);

}

#endif
