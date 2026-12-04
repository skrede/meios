#ifndef HPP_GUARD_MEIOS_XACRO_PYTHON_NUMBER_H
#define HPP_GUARD_MEIOS_XACRO_PYTHON_NUMBER_H

#include <string>
#include <optional>
#include <string_view>

namespace meios::detail
{

// The text grammars of Python 3.14's int() and float(), docs.python.org/3/library/functions.html:
// Unicode decimal digits, single underscores between digits, a sign and surrounding whitespace.

// Canonical decimal text, without leading zeros and with -0 as 0; nothing where int() raises.
std::optional<std::string> python_int(std::string_view text);

// The infinities and nan included; nothing where float() raises.
std::optional<double> python_real(std::string_view text);

}

#endif
