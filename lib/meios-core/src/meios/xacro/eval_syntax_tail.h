#ifndef HPP_GUARD_MEIOS_XACRO_EVAL_SYNTAX_TAIL_H
#define HPP_GUARD_MEIOS_XACRO_EVAL_SYNTAX_TAIL_H

#include "eval_parser.h"

#include <string_view>

namespace meios::detail
{

// A lexical failure CPython's tokenizer also reports refuses wherever it stands, in a part nothing evaluates too.
bool refuse_lexical_fault(parser &p);

// The text past a character the built-in evaluator does not read is judged as Python's tokenizer reads it: its brackets,
// its conditionals and its characters, never where its operators stand.
bool refuse_unread_tail(parser &p, std::string_view source);

}

#endif
