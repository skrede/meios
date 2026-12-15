#include "lexer.h"
#include "eval_parser.h"
#include "lexer_string.h"
#include "token_groups.h"
#include "eval_atom_message.h"
#include "eval_comprehension_scan.h"

#include "meios/xacro/value.h"

#include <string>
#include <vector>
#include <cstddef>
#include <optional>
#include <algorithm>
#include <string_view>
#include <initializer_list>

namespace meios::detail
{
namespace
{

bool one_of(token_kind kind, std::initializer_list<token_kind> set)
{
    return std::find(set.begin(), set.end(), kind) != set.end();
}

bool starts_value(token_kind kind)
{
    return one_of(kind, { token_kind::number, token_kind::string, token_kind::name,
                          token_kind::kw_true, token_kind::kw_false, token_kind::kw_none });
}

// None of these can begin an operand. The argument separator belongs here too: an argument still owing its operand is as
// malformed as a stream that ends owing one.
bool follows_operand(token_kind kind)
{
    return one_of(kind, { token_kind::star, token_kind::slash, token_kind::slash_slash,
                          token_kind::percent, token_kind::star_star, token_kind::less,
                          token_kind::less_equal, token_kind::greater, token_kind::greater_equal,
                          token_kind::equal_equal, token_kind::not_equal, token_kind::kw_and,
                          token_kind::kw_or, token_kind::kw_in, token_kind::kw_is, token_kind::kw_if,
                          token_kind::kw_else, token_kind::kw_for, token_kind::comma });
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

bool malformed_at(const std::vector<token> &tokens, std::size_t i, bool operand_expected, const open_groups &open)
{
    const token_kind kind   = tokens[i].kind;
    const token_kind before = i > 0 ? tokens[i - 1].kind : token_kind::end;
    if(kind == token_kind::colon)
        return !open.admits_colon(operand_expected, before);
    if(!operand_expected)
        return starts_value(kind);
    if(closes_group(kind))
        return !admits_close(tokens, i);
    return follows_operand(kind) && !(kind == token_kind::comma && before == token_kind::colon);
}

// Only what cannot be anything but malformed reports here; an opening bracket, a dot, a lexical failure and an empty
// stream defer to the parser, which reaches each with a more specific message.
std::optional<std::size_t> first_malformed(const std::vector<token> &tokens)
{
    open_groups open;
    bool operand_expected = true;
    for(std::size_t i = 0; i < tokens.size(); ++i)
    {
        const token_kind kind = tokens[i].kind;
        if(kind == token_kind::end)
            return operand_expected && i > 0 ? std::optional<std::size_t>(i) : std::nullopt;
        if(malformed_at(tokens, i, operand_expected, open)) return i;
        open.read(kind, operand_expected);
        // `not` reads the same in either position: leading an operand, or inside the `not in` and
        // `is not` operators.
        if(kind != token_kind::kw_not) operand_expected = !yields_value(kind);
    }
    return std::nullopt;
}

std::string malformed_message(const token &offender)
{
    if(offender.text.empty())
        return "expression ends where an operand is expected";
    return "unexpected '" + std::string(offender.text) + "' in expression";
}

// A colon standing where an operand is owed may open a construct only Python reads; any other misplaced one is malformed.
void refuse_malformed(parser &p, std::size_t at)
{
    const token &offender = p.tokens[at];
    const bool owed       = at == 0 || (!yields_value(p.tokens[at - 1].kind) && p.tokens[at - 1].kind != token_kind::colon);
    const auto fault      = std::ranges::find(p.tokens, token_kind::error, &token::kind);
    if(offender.kind == token_kind::colon && fault != p.tokens.end())
        p.fail(lexical_message(fault->text));
    else if(offender.kind == token_kind::colon && owed)
        p.fail_unsupported(unsupported_message(offender.text));
    else
        p.fail(malformed_message(offender));
}

// A literal the lexer left unread still opens with its quote or its raw prefix.
bool string_literal(const token &one)
{
    if(one.kind == token_kind::string) return true;
    return one.kind == token_kind::unsupported && !one.text.empty()
        && (one.text.front() == '\'' || one.text.front() == '"' || raw_literal(one.text));
}

std::optional<std::string_view> unread_brace(const token &one, std::string_view source)
{
    if(one.kind != token_kind::unsupported || one.text != "{") return std::nullopt;
    return braced_comprehension(source.substr(static_cast<std::size_t>(one.text.data() - source.data()) + 1));
}

// 'lambda' cannot be a Python name, so a token spelled so always opens its construct. A lexical failure anywhere answers
// first, as Python's tokenizer reports it ahead of any construct.
std::optional<std::string_view> python_only(const std::vector<token> &tokens, std::string_view source)
{
    if(std::ranges::any_of(tokens, [](const token &one) { return one.kind == token_kind::error; })) return std::nullopt;
    comprehension_forms forms;
    for(std::size_t i = 0; i < tokens.size(); ++i)
    {
        if(const std::optional<std::string_view> form = forms.read(tokens, i))
            return form;
        if(const std::optional<std::string_view> form = unread_brace(tokens[i], source))
            return form;
        if(tokens[i].kind == token_kind::name && tokens[i].text == "lambda")
            return "a lambda is not read by the built-in evaluator — use eval-python";
        if(i > 0 && tokens[i - 1].kind == token_kind::string && string_literal(tokens[i]))
            return "string literals written side by side are not joined by the built-in evaluator — use eval-python";
    }
    return std::nullopt;
}

}

bool refuse_malformed_syntax(parser &p, std::string_view source)
{
    if(const std::optional<std::string_view> construct = python_only(p.tokens, source))
    {
        p.fail_unsupported(std::string(*construct));
        return true;
    }
    const std::optional<std::size_t> operand  = first_malformed(p.tokens);
    const std::optional<std::size_t> offender = operand ? operand : malformed_comprehension(p.tokens);
    if(!offender) return false;
    refuse_malformed(p, *offender);
    return true;
}

}
