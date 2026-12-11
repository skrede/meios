#ifndef HPP_GUARD_MEIOS_XACRO_EVAL_MEMBERSHIP_H
#define HPP_GUARD_MEIOS_XACRO_EVAL_MEMBERSHIP_H

#include "lexer.h"
#include "eval_parser.h"

#include "meios/xacro/value.h"

namespace meios::detail
{

bool compare_null(parser &p, token_kind op, const value &a, const value &b);

bool identical(parser &p, bool negated, const value &a, const value &b);

}

#endif
