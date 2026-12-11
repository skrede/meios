#ifndef HPP_GUARD_MEIOS_XACRO_FORMAT_OPERANDS_H
#define HPP_GUARD_MEIOS_XACRO_FORMAT_OPERANDS_H

#include "eval_parser.h"
#include "format_spec.h"

#include "meios/xacro/value.h"

#include <span>
#include <cstdint>
#include <optional>

namespace meios::detail
{

// The values a format string's conversions take in order, after CPython's getnextarg (Objects/unicodeobject.c): a
// single operand is a count of -1 taken once, and a key replaces what is taken with that key's value, taken once.
// Only a single sequence or mapping operand may be left untaken, and only a single mapping is looked up by key.
struct format_operands
{
    std::span<const value> listed;
    std::optional<value> mapping;
    value single;
    std::int64_t next;
    std::int64_t count;
    bool keyed;
};

format_operands single_operand(const value &operand);

format_operands listed_operands(std::span<const value> values);

// Fills a '*' width or precision from the operands before answering the value the conversion formats.
std::optional<value> conversion_operand(parser &p, format_spec &spec, format_operands &operands);

bool all_taken(parser &p, const format_operands &operands);

}

#endif
