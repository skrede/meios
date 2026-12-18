#ifndef HPP_GUARD_MEIOS_XACRO_EVAL_TIMESTAMP_USE_H
#define HPP_GUARD_MEIOS_XACRO_EVAL_TIMESTAMP_USE_H

#include "lexer.h"
#include "eval_parser.h"

#include "meios/xacro/value.h"

#include "meios/xacro/detail/timestamp.h"

#include <vector>
#include <string_view>

namespace meios::detail
{

// Python's ==: a date equals a date and a datetime without an offset another such by their fields, and two datetimes
// with offsets are equal when they name one instant. A date never equals a datetime, nor a naive datetime an aware one.
bool same_timestamp(const timestamp &a, const timestamp &b);

// Either operand is a date or a datetime. Equality never refuses; an order Python would raise on refuses as an error.
bool compare_timestamps(parser &p, token_kind op, const value &a, const value &b);

bool same_timestamp_sort(const value &a, const value &b);

bool holds_timestamp(const std::vector<value> &args);

value timestamp_extreme(parser &p, std::string_view name, const std::vector<value> &args);

value refuse_timestamp_use(parser &p, std::string_view what);

value refuse_timestamp_misuse(parser &p, std::string_view what);

}

#endif
