#include "lexer.h"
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
    return token_kind::error;
}

token_kind one_char_kind(char c)
{
    switch(c)
    {
        case '+': return token_kind::plus;
        case '-': return token_kind::minus;
        case '*': return token_kind::star;
        case '/': return token_kind::slash;
        case '%': return token_kind::percent;
        case '(': return token_kind::lparen;
        case ')': return token_kind::rparen;
        case '[': return token_kind::lbracket;
        case ']': return token_kind::rbracket;
        case ',': return token_kind::comma;
        case '.': return token_kind::dot;
        case '<': return token_kind::less;
        case '>': return token_kind::greater;
        // push_symbol's two-character probe runs before this table, which keeps "==" one token.
        case '=': return token_kind::assign;
    }
    return token_kind::error;
}

// The core reads no escape sequence, so a backslash in either quote style refuses as unsupported, left to eval-python,
// which reads escapes. A refusal consumes the rest: nothing resynchronizes.
std::size_t push_string(std::string_view src, std::size_t i, std::vector<token> &out)
{
    const char quote = src[i];
    std::size_t j    = i + 1;
    while(j < src.size() && src[j] != quote && src[j] != '\\') ++j;
    if(j == src.size() || src[j] == '\\')
    {
        const bool unterminated = j == src.size();
        out.push_back(token{ unterminated ? token_kind::error : token_kind::unsupported,
                             src.substr(i) });
        return src.size();
    }
    out.push_back(token{ token_kind::string, src.substr(i, j - i + 1),
                         value{ std::string(src.substr(i + 1, j - i - 1)) } });
    return j + 1;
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

std::size_t push_bytes(std::string_view src, std::size_t i, std::size_t quote, std::vector<token> &out)
{
    const std::size_t close = src.find(src[quote], quote + 1);
    const std::size_t end   = close == std::string_view::npos ? src.size() : close + 1;
    out.push_back(token{ token_kind::error, src.substr(i, end - i) });
    return end;
}

std::size_t push_name(std::string_view src, std::size_t i, std::vector<token> &out)
{
    const std::size_t j        = identifier_run(src, i);
    const std::string_view run = src.substr(i, j - i);
    if(bytes_literal(src.substr(i, j - i + 1))) return push_bytes(src, i, j, out);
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

}

bool bytes_literal(std::string_view text)
{
    const std::size_t quote = text.find_first_of("'\"");
    if(quote == 0 || quote > 2) return false;
    const std::string_view prefix = text.substr(0, quote);
    return std::ranges::count_if(prefix, [](char c) { return c == 'b' || c == 'B'; }) == 1
        && prefix.find_first_not_of("bBrR") == std::string_view::npos;
}

std::vector<token> tokenize(std::string_view source)
{
    std::vector<token> tokens;
    std::size_t i = 0;
    while(i < source.size())
    {
        char c = source[i];
        bool starts_number = std::isdigit(static_cast<unsigned char>(c)) != 0
            || (c == '.' && i + 1 < source.size()
                && std::isdigit(static_cast<unsigned char>(source[i + 1])) != 0);
        if(std::isspace(static_cast<unsigned char>(c)) != 0) { ++i; continue; }
        if(starts_number)              { i = push_number(source, i, tokens); continue; }
        if(opens_identifier(c))        { i = push_name(source, i, tokens); continue; }
        if(c == '\'' || c == '"')      { i = push_string(source, i, tokens); continue; }
        if(c == '#')                   { i = std::min(source.find('\n', i), source.size()); continue; }
        std::size_t consumed = push_symbol(source, i, tokens);
        if(consumed == 0) { tokens.push_back(token{ token_kind::unsupported, source.substr(i, 1) }); break; }
        i += consumed;
    }
    tokens.push_back(token{ token_kind::end, {} });
    return tokens;
}

}
