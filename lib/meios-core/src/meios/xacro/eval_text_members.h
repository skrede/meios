#ifndef HPP_GUARD_MEIOS_XACRO_EVAL_TEXT_MEMBERS_H
#define HPP_GUARD_MEIOS_XACRO_EVAL_TEXT_MEMBERS_H

#include "eval_parser.h"

#include "meios/xacro/value.h"

namespace meios::detail
{

// Both read their call from its '(' on. A string holding a non-ASCII character is not lowered, since Unicode's case
// mapping is a table of its own.
value parse_lower(parser &p, const value &given);
value parse_replace(parser &p, const value &given);

}

#endif
