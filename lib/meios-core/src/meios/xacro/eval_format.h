#ifndef HPP_GUARD_MEIOS_XACRO_EVAL_FORMAT_H
#define HPP_GUARD_MEIOS_XACRO_EVAL_FORMAT_H

#include "eval_parser.h"
#include "format_spec.h"

#include "meios/xacro/value.h"

#include <string>
#include <optional>

namespace meios::detail
{

// Python's printf-style formatting against a single operand: a sequence or a mapping operand may go
// unconverted, any other must fill exactly one conversion.
value format_text(parser &p, const std::string &format, const value &operand);

// The field for one of f F e E g G, padded to its width, or nothing once the parser holds a refusal.
std::optional<std::string> format_real(parser &p, const format_spec &spec, const value &operand);

}

#endif
