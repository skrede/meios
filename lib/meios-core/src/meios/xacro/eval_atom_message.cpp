#include "lexer.h"
#include "lexer_string.h"
#include "number_token.h"
#include "identifier_text.h"
#include "eval_atom_message.h"

#include "meios/xacro/detail/text_form.h"

#include <string>
#include <optional>
#include <string_view>

namespace meios::detail
{

std::string lexical_message(std::string_view text)
{
    if(text == "\n" || text == "\r")
        return "a line break outside brackets cannot continue an expression";
    if(bytes_literal(text))
        return "the bytes literal " + std::string(text) + ' ' + std::string(no_text_form);
    if(raw_literal(text) || (!text.empty() && (text.front() == '\'' || text.front() == '"')))
        return "unterminated string in expression: " + std::string(text);
    if(const std::optional<std::string> fault = identifier_fault(text))
        return *fault;
    if(const std::optional<std::string> fault = number_fault(text))
        return *fault;
    return "unrecognized character in expression: '" + std::string(text) + "'";
}

std::string unsupported_message(std::string_view text)
{
    if(text.empty())
        return "unsupported expression — use eval-python";
    if(raw_literal(text))
        return "the raw string literal " + std::string(text) + " is not read by the built-in evaluator — use eval-python";
    if(triple_quoted(text))
        return "the triple-quoted string literal " + std::string(text) + " is not read by the built-in evaluator — use eval-python";
    if(imaginary_literal(text))
        return "the imaginary literal '" + std::string(text) + "' names a complex number, which the built-in evaluator does not hold — use eval-python";
    return "unsupported expression at '" + std::string(text) + "' — use eval-python";
}

}
