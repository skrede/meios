#ifndef HPP_GUARD_MEIOS_XACRO_EVAL_MATH_RESULT_H
#define HPP_GUARD_MEIOS_XACRO_EVAL_MATH_RESULT_H

#include "eval_parser.h"

#include "meios/xacro/value.h"

namespace meios::detail
{

// The result of a mathematics function, or of a power of two finite operands: refuses an infinity or a NaN, where an
// operator's real_result holds one.
value math_result(parser &p, double number);

}

#endif
