#ifndef HPP_GUARD_MEIOS_XACRO_EVAL_SPLIT_H
#define HPP_GUARD_MEIOS_XACRO_EVAL_SPLIT_H

#include "eval_parser.h"

#include "meios/xacro/value.h"

#include <string>

namespace meios::detail
{

// The call of a string's split member, its opening parenthesis next; binds sep and maxsplit as
// Python's str.split does.
value parse_split(parser &p, const std::string &text);

}

#endif
