#ifndef HPP_GUARD_MEIOS_XACRO_EVAL_MATH_RESULT_H
#define HPP_GUARD_MEIOS_XACRO_EVAL_MATH_RESULT_H

#include "eval_parser.h"

#include "meios/xacro/value.h"

namespace meios::detail
{

using math_fn = double (*)(double);
using binary_math_fn = double (*)(double, double);

// CPython's rule for a mathematics function (math_1 and math_2 in Modules/mathmodule.c): a NaN computed from no NaN
// input, or an infinity computed from finite input only, refuses; any other result is held.
value math_result(parser &p, math_fn fn, double input);

value math_result(parser &p, binary_math_fn fn, double first, double second);

}

#endif
