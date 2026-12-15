#ifndef HPP_GUARD_MEIOS_XACRO_EVAL_SPLIT_H
#define HPP_GUARD_MEIOS_XACRO_EVAL_SPLIT_H

#include "eval_parser.h"

#include "meios/xacro/value.h"

#include <string>
#include <cstdint>
#include <optional>
#include <string_view>

namespace meios::detail
{

// The call of a string's split member, its opening parenthesis next; binds sep and maxsplit as
// Python's str.split does.
value parse_split(parser &p, const value &given);

// How many matches a string's member takes at most, every one when no count is given or it is negative.
std::optional<std::uint64_t> match_count(parser &p, const std::optional<value> &given, std::string_view member);

}

#endif
