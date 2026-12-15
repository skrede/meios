#ifndef HPP_GUARD_MEIOS_XACRO_EVAL_LIST_OPS_H
#define HPP_GUARD_MEIOS_XACRO_EVAL_LIST_OPS_H

#include "eval_parser.h"

#include "meios/xacro/value.h"

namespace meios::detail
{

// Each answers a new list that carries no document origin, and neither does an element taken out of a loaded one, since
// Python's list arithmetic reads past the wrapper xacro puts around a loaded list.
value join_lists(parser &p, const value &a, const value &b);

// A list and an integer count in either order; a count at or below zero yields the empty list.
value repeat_list(parser &p, const value &a, const value &b);

}

#endif
