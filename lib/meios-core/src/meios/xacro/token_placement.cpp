#include "lexer.h"
#include "token_groups.h"
#include "token_placement.h"

#include <vector>
#include <cstddef>
#include <optional>
#include <algorithm>
#include <initializer_list>

namespace meios::detail
{
namespace
{

bool one_of(token_kind kind, std::initializer_list<token_kind> set)
{
    return std::find(set.begin(), set.end(), kind) != set.end();
}

// None of these can begin an operand. The argument separator belongs here too: an argument still owing its operand is as
// malformed as a stream that ends owing one.
bool follows_operand(token_kind kind)
{
    return one_of(kind, { token_kind::star, token_kind::slash, token_kind::slash_slash,
                          token_kind::percent, token_kind::star_star, token_kind::shift_left,
                          token_kind::shift_right, token_kind::ampersand, token_kind::pipe, token_kind::caret, token_kind::less,
                          token_kind::less_equal, token_kind::greater, token_kind::greater_equal,
                          token_kind::equal_equal, token_kind::not_equal, token_kind::kw_and,
                          token_kind::kw_or, token_kind::kw_in, token_kind::kw_is, token_kind::kw_if,
                          token_kind::kw_else, token_kind::kw_for, token_kind::comma });
}

// Against an owed operand a closing bracket is accepted only closing an empty argument list or trailing an argument
// separator or a slice's colon. A bracket depth cannot decide this, since in `f(1 + )` and in `f()` the bracket stands at
// the same depth.
bool admits_close(const std::vector<token> &tokens, std::size_t i)
{
    if(i == 0) return false;
    const token_kind opener =
        tokens[i].kind == token_kind::rparen ? token_kind::lparen : token_kind::lbracket;
    return tokens[i - 1].kind == token_kind::comma || tokens[i - 1].kind == token_kind::colon || tokens[i - 1].kind == opener;
}

}

bool starts_value(token_kind kind)
{
    return one_of(kind, { token_kind::number, token_kind::string, token_kind::name,
                          token_kind::kw_true, token_kind::kw_false, token_kind::kw_none });
}

// A closing bracket the walk has admitted completes a value, and so does a token the lexer
// already rejected -- whose own diagnostic is the one the author needs, so the walk must carry
// on past it rather than speak over it.
bool yields_value(token_kind kind)
{
    return starts_value(kind)
        || one_of(kind, { token_kind::rparen, token_kind::rbracket, token_kind::error,
                          token_kind::unsupported });
}

bool malformed_at(const std::vector<token> &tokens, std::size_t i, bool operand_expected, const open_groups &open)
{
    const token_kind kind   = tokens[i].kind;
    const token_kind before = i > 0 ? tokens[i - 1].kind : token_kind::end;
    if(kind == token_kind::colon)
        return !open.admits_colon(operand_expected, before);
    if(!operand_expected)
        return starts_value(kind) || kind == token_kind::tilde;
    if(closes_group(kind))
        return !admits_close(tokens, i);
    return follows_operand(kind) && !(kind == token_kind::comma && before == token_kind::colon);
}

bool operator_before_not(const std::vector<token> &tokens, std::size_t i, const open_groups &open)
{
    const token_kind before = tokens[i - 1].kind;
    if(before == token_kind::kw_in)
        return !open.after_loop_in();
    if(before == token_kind::kw_not)
        return i > 1 && tokens[i - 2].kind == token_kind::kw_is;
    return one_of(before, { token_kind::plus, token_kind::minus, token_kind::star, token_kind::slash,
                            token_kind::slash_slash, token_kind::percent, token_kind::star_star,
                            token_kind::shift_left, token_kind::shift_right, token_kind::ampersand,
                            token_kind::pipe, token_kind::caret, token_kind::tilde,
                            token_kind::less, token_kind::less_equal, token_kind::greater,
                            token_kind::greater_equal, token_kind::equal_equal, token_kind::not_equal });
}

bool not_without_in(const std::vector<token> &tokens, std::size_t i)
{
    const token_kind after = tokens[i + 1].kind;
    return after != token_kind::kw_in && !starts_value(after);
}

bool empty_subscript(const std::vector<token> &tokens, std::size_t i, const open_groups &open)
{
    return tokens[i].kind == token_kind::rbracket && i > 0 && tokens[i - 1].kind == token_kind::lbracket && open.subscript();
}

bool misplaced_assign(token_kind kind, const open_groups &open)
{
    return kind == token_kind::assign && !open.call();
}

std::optional<std::size_t> malformed_loop_target(const std::vector<token> &tokens)
{
    if(std::ranges::any_of(tokens, [](const token &one) { return one.kind == token_kind::error; }))
        return std::nullopt;
    for(std::size_t i = 0; i + 1 < tokens.size(); ++i)
    {
        const token_kind after = tokens[i + 1].kind;
        if(tokens[i].kind != token_kind::kw_for || one_of(after, { token_kind::name, token_kind::lparen, token_kind::lbracket, token_kind::star }))
            continue;
        const bool owing = follows_operand(after) || closes_group(after) || after == token_kind::end;
        return owing && after != token_kind::kw_for ? i + 1 : i;
    }
    return std::nullopt;
}

}
