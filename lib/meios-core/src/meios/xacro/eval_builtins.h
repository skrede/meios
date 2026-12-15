#ifndef HPP_GUARD_MEIOS_XACRO_EVAL_BUILTINS_H
#define HPP_GUARD_MEIOS_XACRO_EVAL_BUILTINS_H

#include "eval_parser.h"

#include "meios/xacro/value.h"

#include <string_view>

namespace meios::detail
{

// Python's len, str and list. Each is read only as a bare call: under the python namespace it is left to the python
// evaluator, and a property of its name shadows it.
bool builtin_named(std::string_view name);
value builtin_call(parser &p, std::string_view name);

// What list() makes of one value, every element charged before it is kept.
value list_of(parser &p, const value &one);

}

#endif
