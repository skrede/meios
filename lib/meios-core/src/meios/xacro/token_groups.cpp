#include "lexer.h"
#include "token_groups.h"

#include <vector>
#include <cstddef>
#include <string_view>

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

bool pairs(token_kind opener, token_kind closer)
{
    return (opener == token_kind::lparen && closer == token_kind::rparen)
        || (opener == token_kind::lbracket && closer == token_kind::rbracket);
}

open_groups::open_groups()
    : m_loop_in(false), m_levels{ level{ token_kind::end, false, false, false, false, 0 } }
{
}

bool open_groups::admits_colon(bool operand_expected, token_kind before) const
{
    if(!subscript() || m_levels.back().colons == 2)
        return false;
    return !operand_expected || before == token_kind::lbracket || before == token_kind::comma || before == token_kind::colon;
}

bool open_groups::empty() const
{
    return m_levels.size() == 1;
}

bool open_groups::matches(token_kind closer) const
{
    return pairs(m_levels.back().opener, closer);
}

bool open_groups::subscript() const
{
    return m_levels.back().opener == token_kind::lbracket && m_levels.back().follows_value;
}

bool open_groups::call() const
{
    return m_levels.back().opener == token_kind::lparen && m_levels.back().follows_value;
}

bool open_groups::awaiting_else() const
{
    return m_levels.back().awaiting_else;
}

bool open_groups::looped() const
{
    return m_levels.back().looped;
}

bool open_groups::after_loop_in() const
{
    return m_loop_in;
}

std::string_view open_groups::unclosed() const
{
    const level &here = m_levels.back();
    if(empty())
        return "unexpected trailing tokens in expression";
    if(here.opener == token_kind::lparen)
        return here.follows_value ? "expected ')' after arguments" : "expected ')'";
    if(here.follows_value)
        return "expected ']' after a subscript key";
    return here.looped ? "expected ']' to close the comprehension" : "expected ']' to close the list";
}

// A bracket directly after a value opens a subscript or a call, and one where an operand is owed opens a list or a group.
void open_groups::read(token_kind kind, bool operand_expected)
{
    m_loop_in = kind == token_kind::kw_in && m_levels.back().targeting;
    if(opens_group(kind))
        m_levels.push_back(level{ kind, !operand_expected, false, false, false, 0 });
    else if(closes_group(kind) && !empty())
        m_levels.pop_back();
    else if(kind == token_kind::comma)
        m_levels.back().colons = 0;
    else if(kind == token_kind::colon)
        ++m_levels.back().colons;
    else
        read_clause(kind);
}

// After a comprehension's `for` an `if` filters the loop rather than opening a conditional.
void open_groups::read_clause(token_kind kind)
{
    level &here = m_levels.back();
    if(kind == token_kind::kw_if && !here.looped)
        here.awaiting_else = true;
    else if(kind == token_kind::kw_else)
        here.awaiting_else = false;
    else if(kind == token_kind::kw_for)
        here.looped = here.targeting = true;
    else if(kind == token_kind::kw_in)
        here.targeting = false;
}

}
