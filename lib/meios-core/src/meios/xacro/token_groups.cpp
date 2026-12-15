#include "lexer.h"
#include "token_groups.h"

#include <vector>
#include <cstddef>

namespace meios::detail
{

bool opens_group(token_kind kind)
{
    return kind == token_kind::lparen || kind == token_kind::lbracket;
}

bool closes_group(token_kind kind)
{
    return kind == token_kind::rparen || kind == token_kind::rbracket;
}

open_groups::open_groups()
    : m_groups()
{
}

bool open_groups::admits_colon(bool operand_expected, token_kind before) const
{
    if(m_groups.empty() || !m_groups.back().subscript || m_groups.back().colons == 2)
        return false;
    return !operand_expected || before == token_kind::lbracket || before == token_kind::comma || before == token_kind::colon;
}

// A bracket directly after a value opens a subscript, and one where an operand is owed opens a list.
void open_groups::read(token_kind kind, bool operand_expected)
{
    if(opens_group(kind))
        m_groups.push_back(group{ kind == token_kind::lbracket && !operand_expected, 0 });
    else if(m_groups.empty())
        return;
    else if(closes_group(kind))
        m_groups.pop_back();
    else if(kind == token_kind::comma)
        m_groups.back().colons = 0;
    else if(kind == token_kind::colon)
        ++m_groups.back().colons;
}

}
