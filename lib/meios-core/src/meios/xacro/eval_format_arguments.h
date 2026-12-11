#ifndef HPP_GUARD_MEIOS_XACRO_EVAL_FORMAT_ARGUMENTS_H
#define HPP_GUARD_MEIOS_XACRO_EVAL_FORMAT_ARGUMENTS_H

#include "eval_parser.h"

#include "meios/xacro/value.h"

namespace meios::detail
{

// After a string, a parenthesized group that is empty or holds a comma at its own depth is the list of values '%'
// formats against. It is the one place the built-in evaluator reads a tuple, and it holds no value of its own.
value parse_percent_operand(parser &p, const value &left);

// A comma list anywhere else is a tuple, which is left to eval-python.
value parse_parenthesized(parser &p);

}

#endif
