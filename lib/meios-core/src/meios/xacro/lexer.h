#ifndef HPP_GUARD_MEIOS_XACRO_LEXER_H
#define HPP_GUARD_MEIOS_XACRO_LEXER_H

#include "meios/xacro/value.h"

#include <string>
#include <vector>
#include <string_view>

namespace meios::detail
{

enum class token_kind
{
    number,
    string,
    name,
    kw_true,
    kw_false,
    kw_none,
    kw_and,
    kw_or,
    kw_not,
    kw_if,
    kw_else,
    kw_in,
    kw_is,
    kw_for,
    plus,
    minus,
    star,
    slash,
    slash_slash,
    percent,
    star_star,
    shift_left,
    shift_right,
    ampersand,
    pipe,
    caret,
    tilde,
    lparen,
    rparen,
    lbracket,
    rbracket,
    comma,
    colon,
    dot,
    less,
    less_equal,
    greater,
    greater_equal,
    equal_equal,
    not_equal,
    assign,
    end,
    error,
    unsupported,
};

struct token
{
    token_kind kind;
    std::string_view text;
    value leaf;
    std::string spelling;
};

// A non-ASCII name reads under its token's NFKC spelling.
inline std::string_view name_of(const token &one)
{
    return one.spelling.empty() ? one.text : std::string_view(one.spelling);
}

// A bytes literal opens with one of Python's bytes prefixes, b alone or beside r, in either case.
bool bytes_literal(std::string_view text);

// The parser's stream ends at a closed literal the built-in evaluator leaves unread; a scan for the names an evaluator
// reads goes on past it, as Python's tokenizer does. A check of the text past an unread character also reads past a lone
// unread character and joins a line a backslash continues.
enum class past_unread_literal
{
    stop,
    read_on,
    read_through,
};

std::vector<token> tokenize(std::string_view source, past_unread_literal past = past_unread_literal::stop);

}

#endif
