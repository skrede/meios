#ifndef HPP_GUARD_MEIOS_XACRO_EVAL_SLICE_H
#define HPP_GUARD_MEIOS_XACRO_EVAL_SLICE_H

#include "eval_parser.h"

#include "meios/xacro/value.h"

namespace meios::detail
{

// What a subscript of `base` answers, its opening bracket read: one element or key, or a slice of a list.
value subscripted(parser &p, const value &base);

}

#endif
