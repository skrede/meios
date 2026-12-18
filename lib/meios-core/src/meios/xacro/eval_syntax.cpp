#include "lexer.h"
#include "eval_parser.h"
#include "lexer_string.h"
#include "token_groups.h"
#include "token_placement.h"
#include "eval_syntax_tail.h"
#include "eval_atom_message.h"
#include "eval_comprehension_scan.h"

#include "meios/xacro/value.h"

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

std::string malformed_message(const token &offender)
{
    if(offender.text.empty())
        return "expression ends where an operand is expected";
    return "unexpected '" + std::string(offender.text) + "' in expression";
}

// An empty message leaves the wording to the offender itself.
struct syntax_fault
{
    std::size_t at;
    std::string message;
};

// Each of these refuses with the text the parser gives the same fault where it reaches it, so a fault reads alike whether
// or not its arm is taken.
std::optional<std::string> misplaced_clause(const std::vector<token> &tokens, std::size_t i, const open_groups &open)
{
    const token_kind kind = tokens[i].kind;
    const bool ends_part  = kind == token_kind::comma || kind == token_kind::colon || closes_group(kind);
    if(open.awaiting_else() && (ends_part || kind == token_kind::kw_if))
        return std::string(missing_else);
    if(open.awaiting_else() && kind == token_kind::kw_for)
        return malformed_message(tokens[i]);
    if(closes_group(kind) && !open.matches(kind))
        return std::string(open.unclosed());
    if(kind == token_kind::kw_else && !open.awaiting_else())
        return open.looped() ? malformed_message(tokens[i]) : std::string(open.unclosed());
    return std::nullopt;
}

std::optional<std::string> misplaced(const std::vector<token> &tokens, std::size_t i, bool operand_expected, const open_groups &open)
{
    const token_kind kind = tokens[i].kind;
    const bool owed_word  = operand_expected && (kind == token_kind::dot || misplaced_assign(kind, open));
    const bool owed_not   = kind == token_kind::kw_not && operand_expected && i > 0 && operator_before_not(tokens, i, open);
    if(kind == token_kind::dot && operand_expected && i > 0 && tokens[i - 1].kind == token_kind::dot)
        return std::string("dotted access in an expression — use eval-python");
    if(owed_word || owed_not || empty_subscript(tokens, i, open))
        return unsupported_message(tokens[i].text);
    if((kind == token_kind::kw_not && !operand_expected && not_without_in(tokens, i)) || misplaced_assign(kind, open))
        return std::string(open.unclosed());
    return misplaced_clause(tokens, i, open);
}

// A stream the lexer cut short at a construct it leaves unread is not judged at its end.
std::optional<syntax_fault> ended(const std::vector<token> &tokens, std::size_t i, bool operand_expected, const open_groups &open)
{
    if(operand_expected && i > 0)
        return syntax_fault{ i, {} };
    if(i > 0 && tokens[i - 1].kind == token_kind::unsupported)
        return std::nullopt;
    if(open.awaiting_else())
        return syntax_fault{ i, std::string(missing_else) };
    if(!open.empty())
        return syntax_fault{ i, std::string(open.unclosed()) };
    return std::nullopt;
}

// Only what cannot be anything but malformed reports here; an opening bracket, a lexical failure and an empty stream defer
// to the parser, which reaches each with a more specific message.
std::optional<syntax_fault> first_malformed(const std::vector<token> &tokens)
{
    open_groups open;
    bool operand_expected = true;
    for(std::size_t i = 0; i < tokens.size(); ++i)
    {
        const token_kind kind = tokens[i].kind;
        if(kind == token_kind::end)
            return ended(tokens, i, operand_expected, open);
        if(malformed_at(tokens, i, operand_expected, open))
            return syntax_fault{ i, {} };
        if(std::optional<std::string> placed = misplaced(tokens, i, operand_expected, open))
            return syntax_fault{ i, std::move(*placed) };
        open.read(kind, operand_expected);
        // `not` reads the same leading an operand and inside the `not in` and `is not` operators.
        if(kind != token_kind::kw_not) operand_expected = !yields_value(kind);
    }
    return std::nullopt;
}

// A lexical failure answers ahead of every fault the walk words itself, as Python's tokenizer reports it first. A colon
// standing where an operand is owed may open a construct only Python reads; any other misplaced one is malformed.
void refuse_malformed(parser &p, const syntax_fault &fault)
{
    const token &offender = p.tokens[fault.at];
    const bool owed       = fault.at == 0 || (!yields_value(p.tokens[fault.at - 1].kind) && p.tokens[fault.at - 1].kind != token_kind::colon);
    const auto lexical    = std::ranges::find(p.tokens, token_kind::error, &token::kind);
    if((offender.kind == token_kind::colon || !fault.message.empty()) && lexical != p.tokens.end())
        p.fail(lexical_message(lexical->text));
    else if(!fault.message.empty())
        p.fail(fault.message);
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
    if(const std::optional<std::size_t> target = malformed_loop_target(p.tokens))
    {
        refuse_malformed(p, syntax_fault{ *target, {} });
        return true;
    }
    if(const std::optional<std::string_view> construct = python_only(p.tokens, source))
    {
        p.fail_unsupported(std::string(*construct));
        return true;
    }
    std::optional<syntax_fault> offender = first_malformed(p.tokens);
    // The comprehension scan answers ahead of every fault the walk words itself, so a loop it refuses keeps that answer.
    const bool worded = !offender || !offender->message.empty();
    if(const std::optional<std::size_t> loop = worded ? malformed_comprehension(p.tokens) : std::nullopt)
        offender = syntax_fault{ *loop, {} };
    if(offender)
    {
        refuse_malformed(p, *offender);
        return true;
    }
    const bool cut = p.tokens.size() > 1 && p.tokens[p.tokens.size() - 2].kind == token_kind::unsupported;
    return refuse_lexical_fault(p) || (cut && refuse_unread_tail(p, source));
}

}
