#ifndef HPP_GUARD_MEIOS_XACRO_TOKEN_GROUPS_H
#define HPP_GUARD_MEIOS_XACRO_TOKEN_GROUPS_H

#include "lexer.h"

#include <vector>
#include <cstddef>

namespace meios::detail
{

bool opens_group(token_kind kind);
bool closes_group(token_kind kind);

// The groups open at one position of a walk over the tokens. A colon stands only directly inside a subscript, at most
// twice in each of the parts its commas separate, and an absent slice bound beside one owes no operand.
class open_groups
{
public:
    open_groups();

    // `operand_expected` and `before` describe the position of the colon: whether an operand is owed there, and the token it follows.
    bool admits_colon(bool operand_expected, token_kind before) const;

    void read(token_kind kind, bool operand_expected);

private:
    struct group
    {
        bool subscript;
        std::size_t colons;
    };

    std::vector<group> m_groups;
};

}

#endif
