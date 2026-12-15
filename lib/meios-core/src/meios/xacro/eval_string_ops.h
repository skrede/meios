#ifndef HPP_GUARD_MEIOS_XACRO_EVAL_STRING_OPS_H
#define HPP_GUARD_MEIOS_XACRO_EVAL_STRING_OPS_H

#include "eval_parser.h"

#include "meios/xacro/value.h"

#include <compare>
#include <cstdint>
#include <optional>
#include <string_view>

namespace meios::detail
{

// The count a string or a list repeats by, where `repeated` names which in a refusal. A count past 64 bits is a fault even
// beside an empty one.
std::optional<std::int64_t> repetition_count(parser &p, const value &count, std::string_view repeated);

// A string and an integer count in either order; a count at or below zero yields the empty string.
value repeat_text(parser &p, const value &a, const value &b);

// No order unless both are strings. UTF-8 byte order is code-point order, so comparing bytes orders
// the text as its code points.
std::optional<std::strong_ordering> text_order(const value &a, const value &b);

}

#endif
