#ifndef HPP_GUARD_MEIOS_XACRO_EVAL_FORMAT_H
#define HPP_GUARD_MEIOS_XACRO_EVAL_FORMAT_H

#include "eval_parser.h"
#include "format_spec.h"

#include "meios/xacro/value.h"

#include <span>
#include <string>
#include <optional>

namespace meios::detail
{

// Python's printf-style formatting against a single operand: a sequence or a mapping operand may go
// unconverted, any other must fill exactly one conversion; a mapping also fills conversions naming its keys.
value format_text(parser &p, const std::string &format, const value &operand);

// Every value of the argument list fills exactly one conversion, or one '*' width or precision.
value format_text(parser &p, const std::string &format, std::span<const value> listed);

// The field for one of f F e E g G, padded to its width, or nothing once the parser holds a refusal.
std::optional<std::string> format_real(parser &p, const format_spec &spec, const value &operand);

// d i u x X o: a real under d i u writes its integer part, and a precision is a least count of digits.
std::optional<std::string> format_integer(parser &p, const format_spec &spec, const value &operand);

// s writes the text a ${} writes and c one character; r and a write what s writes for any value but a string, which
// they would quote. A width or precision counts code points, not bytes.
std::optional<std::string> format_string(parser &p, const format_spec &spec, const value &operand);

}

#endif
