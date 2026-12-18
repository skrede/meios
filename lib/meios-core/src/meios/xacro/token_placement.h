#ifndef HPP_GUARD_MEIOS_XACRO_TOKEN_PLACEMENT_H
#define HPP_GUARD_MEIOS_XACRO_TOKEN_PLACEMENT_H

#include "lexer.h"
#include "token_groups.h"

#include <vector>
#include <cstddef>
#include <optional>

namespace meios::detail
{

bool starts_value(token_kind kind);
bool yields_value(token_kind kind);

bool malformed_at(const std::vector<token> &tokens, std::size_t i, bool operand_expected, const open_groups &open);

// `not` begins an operand only where Python's `not_test` may begin; an arithmetic or comparison operator, a sign and the
// `not` of `is not` each ask for a narrower operand. Asked only at an index past the first.
bool operator_before_not(const std::vector<token> &tokens, std::size_t i, const open_groups &open);

// After an operand `not` stands only as the first word of `not in`; an operand following it is refused at that operand.
bool not_without_in(const std::vector<token> &tokens, std::size_t i);

bool empty_subscript(const std::vector<token> &tokens, std::size_t i, const open_groups &open);

// A keyword argument is the one place `=` stands, so one outside a call's own parentheses is malformed; what a call admits
// beside it is the call's to judge.
bool misplaced_assign(token_kind kind, const open_groups &open);

// Where a comprehension whose loop binds no name, bracketed target or starred target is refused: at the token after its
// `for` when an owed operand refuses that token anyway, and otherwise at the `for`. A stream holding a lexical failure is
// left to that failure.
std::optional<std::size_t> malformed_loop_target(const std::vector<token> &tokens);

}

#endif
