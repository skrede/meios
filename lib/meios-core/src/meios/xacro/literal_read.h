#ifndef HPP_GUARD_MEIOS_XACRO_LITERAL_READ_H
#define HPP_GUARD_MEIOS_XACRO_LITERAL_READ_H

#include "meios/xacro/value.h"

#include <optional>
#include <string_view>

namespace meios::detail
{

// xacro's Table._eval_literal: enclosing single quotes go, a value holding '_' stays text, then int(), float() and the
// four boolean spellings are tried in order. An integer past the digit ceiling keeps its canonical digits as text, and
// a non-finite real keeps the text as written.
value read_literal(std::string_view text);

// A bound string is read as a literal, kept source losing only its enclosing quotes; a value of any other kind keeps its
// type.
value read_literal(const value &bound);

// An optional '-' and decimal digits: an integer when the number fits 64 bits, else a wide integer up to
// wide_digit_ceiling digits.
std::optional<value> integer_literal(std::string_view digits);

}

#endif
