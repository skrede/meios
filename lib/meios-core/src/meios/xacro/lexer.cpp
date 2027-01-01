#include "lexer.h"
#include "lexer_string.h"
#include "number_token.h"
#include "identifier_text.h"

#include "meios/xacro/value.h"

#include <cctype>
#include <string>
#include <vector>
#include <cstddef>
#include <utility>
#include <optional>
#include <algorithm>
#include <string_view>

namespace meios::detail
{
namespace
{

token classify_name(std::string_view word)
{
    if(word == "True")  return token{ token_kind::kw_true, word };
    if(word == "False") return token{ token_kind::kw_false, word };
    if(word == "None")  return token{ token_kind::kw_none, word };
    if(word == "and")   return token{ token_kind::kw_and, word };
    if(word == "or")    return token{ token_kind::kw_or, word };
    if(word == "not")   return token{ token_kind::kw_not, word };
    if(word == "if")    return token{ token_kind::kw_if, word };
    if(word == "else")  return token{ token_kind::kw_else, word };
    if(word == "in")    return token{ token_kind::kw_in, word };
    if(word == "is")    return token{ token_kind::kw_is, word };
    if(word == "for")   return token{ token_kind::kw_for, word };
    return token{ token_kind::name, word };
}

token_kind two_char_kind(std::string_view pair)
{
    if(pair == "**") return token_kind::star_star;
    if(pair == "//") return token_kind::slash_slash;
    if(pair == "<=") return token_kind::less_equal;
    if(pair == ">=") return token_kind::greater_equal;
    if(pair == "==") return token_kind::equal_equal;
    if(pair == "!=") return token_kind::not_equal;
    if(pair == "<<") return token_kind::shift_left;
    if(pair == ">>") return token_kind::shift_right;
    return token_kind::error;
}

struct symbol
{
    char text;
    token_kind kind;
};

// push_symbol's two-character probe runs before this table, which keeps "==" one token.
constexpr symbol symbols[] = {{'+', token_kind::plus},     {'-', token_kind::minus},    {'*', token_kind::star},      {'/', token_kind::slash},
                              {'%', token_kind::percent},  {'(', token_kind::lparen},   {')', token_kind::rparen},    {'[', token_kind::lbracket},
                              {']', token_kind::rbracket}, {',', token_kind::comma},    {':', token_kind::colon},     {'.', token_kind::dot},
                              {'<', token_kind::less},     {'>', token_kind::greater},  {'=', token_kind::assign},    {'&', token_kind::ampersand},
                              {'|', token_kind::pipe},     {'^', token_kind::caret},    {'~', token_kind::tilde}};

token_kind one_char_kind(char c)
{
    const symbol *found = std::ranges::find(symbols, c, &symbol::text);
    return found == std::ranges::end(symbols) ? token_kind::error : found->kind;
}

bool ascii_text(std::string_view text)
{
    return std::ranges::all_of(text, [](char c) { return static_cast<std::uint8_t>(c) < 0x80; });
}

// Python reports a character no identifier admits ahead of any syntax error, so the run replaces the stream unless an
// earlier lexical fault stands. A constant spelling does too, though Python reports some syntax errors ahead of it.
std::size_t push_fault(std::string_view src, std::string_view run, std::vector<token> &out)
{
    if(std::ranges::none_of(out, [](const token &one) { return one.kind == token_kind::error; }))
        out.clear();
    out.push_back(token{ token_kind::error, run });
    return src.size();
}

std::size_t push_name(std::string_view src, std::size_t i, std::vector<token> &out)
{
    const std::size_t j        = identifier_run(src, i);
    const std::string_view run = src.substr(i, j - i);
    if(bytes_literal(src.substr(i, j - i + 1))) return push_bytes(src, i, j, out);
    if(raw_literal(src.substr(i, j - i + 1)))   return push_unread_literal(src, i, j, out);
    if(ascii_text(run)) { out.push_back(classify_name(run)); return j; }
    std::optional<std::string> spelling = read_spelling(run);
    if(!spelling) return push_fault(src, run, out);
    out.push_back(token{ token_kind::name, run, value{}, std::move(*spelling) });
    return j;
}

std::size_t push_symbol(std::string_view src, std::size_t i, std::vector<token> &out)
{
    token_kind two = two_char_kind(src.substr(i, 2));
    if(two != token_kind::error) { out.push_back(token{ two, src.substr(i, 2) }); return 2; }
    token_kind one = one_char_kind(src[i]);
    if(one != token_kind::error) { out.push_back(token{ one, src.substr(i, 1) }); return 1; }
    return 0;
}

std::size_t push_next(std::string_view src, std::size_t i, std::vector<token> &out)
{
    const char c             = src[i];
    const bool starts_number = std::isdigit(static_cast<unsigned char>(c)) != 0
        || (c == '.' && i + 1 < src.size() && std::isdigit(static_cast<unsigned char>(src[i + 1])) != 0);
    if(starts_number)         return push_number(src, i, out);
    if(opens_identifier(c))   return push_name(src, i, out);
    if(c == '\'' || c == '"') return push_string(src, i, out);
    const std::size_t consumed = push_symbol(src, i, out);
    if(consumed != 0) return i + consumed;
    out.push_back(token{ token_kind::unsupported, src.substr(i, 1) });
    return src.size();
}

// A brace is an unread character, which ends the stream unless it is read through.
std::size_t next_depth(std::size_t depth, const token &one)
{
    const bool unread = one.kind == token_kind::unsupported;
    if(one.kind == token_kind::lparen || one.kind == token_kind::lbracket || (unread && one.text == "{")) return depth + 1;
    const bool closes = one.kind == token_kind::rparen || one.kind == token_kind::rbracket || (unread && one.text == "}");
    return closes && depth > 0 ? depth - 1 : depth;
}

std::size_t resume(std::string_view src, std::size_t start, std::size_t i, past_unread_literal past, std::vector<token> &out)
{
    if(const std::optional<std::size_t> literal = closed_literal_end(src, start)) return *literal;
    if(past != past_unread_literal::read_through || out.back().text.size() != 1) return i;
    if(out.back().text != "\\" || start + 1 == src.size() || !line_break(src[start + 1])) return start + 1;
    out.pop_back();
    return start + (src.substr(start + 1, 2) == "\r\n" ? 3 : 2);
}

}

bool bytes_literal(std::string_view text)
{
    const std::size_t quote = text.find_first_of("'\"");
    if(quote == 0 || quote > 2) return false;
    const std::string_view prefix = text.substr(0, quote);
    return std::ranges::count_if(prefix, [](char c) { return c == 'b' || c == 'B'; }) == 1
        && prefix.find_first_not_of("bBrR") == std::string_view::npos;
}

// Python's tokenizer ends the logical line at a line break outside brackets, so a break followed by another token
// cannot continue the expression. The break replaces the stream as a lexical fault does, so the parser reports it.
std::vector<token> tokenize(std::string_view source, past_unread_literal past)
{
    std::vector<token> tokens;
    std::size_t depth    = 0;
    std::size_t line_end = std::string_view::npos;
    std::size_t i        = 0;
    while(i < source.size())
    {
        const char c = source[i];
        if(line_break(c) && depth == 0 && !tokens.empty() && line_end == std::string_view::npos) line_end = i;
        if(std::isspace(static_cast<unsigned char>(c)) != 0) { ++i; continue; }
        if(c == '#') { i = skip_comment(source, i); continue; }
        if(line_end != std::string_view::npos) { push_fault(source, source.substr(line_end, 1), tokens); break; }
        const std::size_t start = i;
        i                       = push_next(source, i, tokens);
        depth                   = next_depth(depth, tokens.back());
        if(past != past_unread_literal::stop && tokens.back().kind == token_kind::unsupported)
            i = resume(source, start, i, past, tokens);
    }
    tokens.push_back(token{ token_kind::end, {} });
    return tokens;
}

}
