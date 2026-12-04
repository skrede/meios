#ifndef HPP_GUARD_MEIOS_CLI_LABEL_ESCAPE_H
#define HPP_GUARD_MEIOS_CLI_LABEL_ESCAPE_H

#include <string>
#include <string_view>

namespace meios::cli
{

// A hostile link name could forge DOT structure or a terminal escape sequence through the quote, the backslash
// or a control byte.
std::string escape_dot(std::string_view name);

// A crafted name could otherwise inject an escape sequence into the terminal.
std::string escape_ascii(std::string_view name);

}

#endif
