#ifndef HPP_GUARD_MEIOS_XACRO_EVAL_MEMBERSHIP_H
#define HPP_GUARD_MEIOS_XACRO_EVAL_MEMBERSHIP_H

#include "lexer.h"
#include "eval_parser.h"

#include "meios/xacro/value.h"

namespace meios::detail
{

// A relational comparison with the null value on either side: only equality reads, and it holds
// only between two nulls.
bool compare_null(parser &p, token_kind op, const value &a, const value &b);

// An identity test, `is` or `is not` by `negated`, read only against the null value on its right.
bool identical(parser &p, bool negated, const value &a, const value &b);

}

#endif
