#ifndef HPP_GUARD_MEIOS_XACRO_EVAL_COMPREHENSION_H
#define HPP_GUARD_MEIOS_XACRO_EVAL_COMPREHENSION_H

#include "eval_parser.h"

#include "meios/xacro/value.h"

namespace meios::detail
{

// Asked directly after an opening bracket.
bool opens_comprehension(const parser &p);
value parse_comprehension(parser &p);

}

#endif
