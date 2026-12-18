#include "lexer.h"
#include "eval_parser.h"
#include "number_scan.h"
#include "eval_syntax_tail.h"
#include "eval_atom_message.h"

#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <algorithm>
#include <string_view>

namespace meios::detail
{
namespace
{

struct tail_level
{
    char opener;
    bool awaiting_else;
    bool looped;
};

// CPython reads a bytes literal and a well-formed prefixed integer of any width, both of which this lexer leaves as errors.
bool python_reads(const token &one)
{
    if(one.kind != token_kind::error) return false;
    if(bytes_literal(one.text)) return true;
    if(one.text.size() < 2 || one.text.front() != '0') return false;
    const number_scan s = read_number(one.text, 0);
    return s.base != 10 && s.fault == number_flaw::none && s.at == one.text.size();
}

// From Python 3.12 on, a formatted or template string nests its own quotes, which this lexer does not follow.
bool formatted_string(const std::vector<token> &tokens, std::size_t i)
{
    const std::string_view prefix = tokens[i].text;
    const std::string_view next   = tokens[i + 1].text;
    const bool glued              = !next.empty() && next.data() == prefix.data() + prefix.size() && (next.front() == '\'' || next.front() == '"');
    return tokens[i].kind == token_kind::name && glued && prefix.size() <= 2
        && prefix.find_first_not_of("fFrRtT") == std::string_view::npos && prefix.find_first_of("fFtT") != std::string_view::npos;
}

std::string unexpected(const token &one)
{
    return "unexpected '" + std::string(one.text) + "' in expression";
}

std::optional<std::string> unreadable(const token &one)
{
    if(one.kind == token_kind::error && !python_reads(one)) return lexical_message(one.text);
    if(one.kind != token_kind::unsupported || one.text.size() != 1) return std::nullopt;
    const auto code = static_cast<std::uint8_t>(one.text.front());
    if(code < 0x20 || code == 0x7f) return lexical_message(one.text);
    return std::string_view("$?`;!\\").find(one.text.front()) == std::string_view::npos ? std::nullopt : std::optional(unexpected(one));
}

char bracket_of(const token &one)
{
    if(one.kind == token_kind::lparen || one.kind == token_kind::rparen) return '(';
    if(one.kind == token_kind::lbracket || one.kind == token_kind::rbracket) return '[';
    const bool brace = one.kind == token_kind::unsupported && (one.text == "{" || one.text == "}");
    return brace ? '{' : '\0';
}

bool closes(const token &one)
{
    return one.kind == token_kind::rparen || one.kind == token_kind::rbracket || (one.kind == token_kind::unsupported && one.text == "}");
}

std::string unclosed(char opener)
{
    const char closer = opener == '(' ? ')' : opener == '[' ? ']' : '}';
    return std::string("expected '") + closer + "'";
}

// An unparenthesized conditional owes its 'else' at its own level, where after a loop's 'for' an 'if' is a filter instead.
std::optional<std::string> misplaced(std::vector<tail_level> &levels, const token &one)
{
    tail_level &here      = levels.back();
    const token_kind kind = one.kind;
    const char bracket    = bracket_of(one);
    const bool closing    = bracket != '\0' && closes(one);
    if(here.awaiting_else && (kind == token_kind::comma || kind == token_kind::colon || kind == token_kind::kw_for || closing))
        return std::string(missing_else);
    if(kind == token_kind::kw_else && !here.awaiting_else) return unexpected(one);
    if(closing && levels.size() == 1) return unexpected(one);
    if(closing && here.opener != bracket) return unclosed(here.opener);
    here.awaiting_else = kind == token_kind::kw_if ? !here.looped : here.awaiting_else && kind != token_kind::kw_else;
    here.looped        = here.looped || kind == token_kind::kw_for;
    if(closing) levels.pop_back();
    else if(bracket != '\0') levels.push_back(tail_level{ bracket, false, false });
    return std::nullopt;
}

std::optional<std::string> ended(const std::vector<tail_level> &levels)
{
    if(levels.back().awaiting_else) return std::string(missing_else);
    if(levels.size() > 1) return unclosed(levels.back().opener);
    return std::nullopt;
}

// The stream the parser holds is charged already, so only what the cut left unread is new to the session's budget.
bool charged(parser &p, std::size_t count)
{
    const std::size_t unread = count > p.tokens.size() ? count - p.tokens.size() : 0;
    return p.session.charge_tokens(unread, p.log, p.anchor) && p.session.admits_expression_tokens(count, p.log, p.anchor);
}

// What follows a formatted string, or an exempt literal that ended the stream, is not read, so nothing past it is judged.
std::optional<std::string> first_fault(const std::vector<token> &tokens)
{
    std::vector<tail_level> levels{ tail_level{ '\0', false, false } };
    for(std::size_t i = 0; tokens[i].kind != token_kind::end; ++i)
    {
        if(formatted_string(tokens, i) || (python_reads(tokens[i]) && tokens[i + 1].kind == token_kind::end))
            return std::nullopt;
        std::optional<std::string> fault = unreadable(tokens[i]);
        if(!fault) fault = misplaced(levels, tokens[i]);
        if(fault) return fault;
    }
    return ended(levels);
}

}

bool refuse_lexical_fault(parser &p)
{
    const auto fault = std::ranges::find_if(p.tokens, [](const token &one) { return one.kind == token_kind::error && !python_reads(one); });
    if(fault == p.tokens.end()) return false;
    p.fail(lexical_message(fault->text));
    return true;
}

bool refuse_unread_tail(parser &p, std::string_view source)
{
    const std::vector<token> tokens = tokenize(source, past_unread_literal::read_through);
    if(!charged(p, tokens.size()))
    {
        p.refuse_exhausted();
        return true;
    }
    const std::optional<std::string> fault = first_fault(tokens);
    if(fault) p.fail(*fault);
    return fault.has_value();
}

}
