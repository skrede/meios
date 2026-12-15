#ifndef HPP_GUARD_MEIOS_XACRO_EVAL_ATOM_MESSAGE_H
#define HPP_GUARD_MEIOS_XACRO_EVAL_ATOM_MESSAGE_H

#include <string>
#include <string_view>

namespace meios::detail
{

// Why the lexer rejected `text`, the spelling of an error token.
std::string lexical_message(std::string_view text);

// Why no operand is read from `text`, which the built-in evaluator leaves to eval-python.
std::string unsupported_message(std::string_view text);

}

#endif
