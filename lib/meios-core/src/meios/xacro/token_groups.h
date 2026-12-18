#ifndef HPP_GUARD_MEIOS_XACRO_TOKEN_GROUPS_H
#define HPP_GUARD_MEIOS_XACRO_TOKEN_GROUPS_H

#include "lexer.h"

#include <vector>
#include <cstddef>
#include <string_view>

namespace meios::detail
{

bool opens_group(token_kind kind);
bool closes_group(token_kind kind);
bool pairs(token_kind opener, token_kind closer);

// The levels open at one position of a walk over the tokens, the expression's own outermost one beneath every group. A
// colon stands only directly inside a subscript, at most twice in each of the parts its commas separate, and an absent
// slice bound beside one owes no operand. A level also holds what a conditional or a comprehension read in it still owes.
class open_groups
{
    struct level
    {
        token_kind opener;
        bool follows_value;
        bool awaiting_else;
        bool looped;
        bool targeting;
        std::size_t colons;
    };

public:
    open_groups();

    // `operand_expected` and `before` describe the position of the colon: whether an operand is owed there, and the token it follows.
    bool admits_colon(bool operand_expected, token_kind before) const;

    bool empty() const;

    bool matches(token_kind closer) const;

    bool subscript() const;

    bool call() const;

    bool awaiting_else() const;

    bool looped() const;

    bool after_loop_in() const;

    // What the parser reports where the innermost group is left unclosed, which at the outermost level is a token past
    // the end of the expression.
    std::string_view unclosed() const;

    void read(token_kind kind, bool operand_expected);

private:
    bool m_loop_in;
    std::vector<level> m_levels;

    void read_clause(token_kind kind);
};

}

#endif
