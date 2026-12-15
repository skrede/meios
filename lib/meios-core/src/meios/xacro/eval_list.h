#ifndef HPP_GUARD_MEIOS_XACRO_EVAL_LIST_H
#define HPP_GUARD_MEIOS_XACRO_EVAL_LIST_H

#include "eval_parser.h"

#include "meios/xacro/value.h"

namespace meios::detail
{

// A bracket list literal or a list comprehension, its opening bracket next. The sequence carries no document origin, so it has no member path.
value parse_list(parser &p);

}

#endif
