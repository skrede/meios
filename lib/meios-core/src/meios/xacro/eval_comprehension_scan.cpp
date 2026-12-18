#include "lexer.h"
#include "token_groups.h"
#include "reference_names.h"
#include "eval_comprehension_scan.h"

#include <vector>
#include <cstddef>
#include <optional>
#include <algorithm>
#include <string_view>

namespace meios::detail
{
namespace
{

constexpr std::string_view generator = "a generator expression is not read by the built-in evaluator — use eval-python";
constexpr std::string_view nested    = "a nested 'for' in one comprehension is not read by the built-in evaluator — use eval-python";
constexpr std::string_view unpacking = "unpacking in the 'for' of a comprehension is not read by the built-in evaluator — use eval-python";
constexpr std::string_view braced    = "a set or mapping comprehension is not read by the built-in evaluator — use eval-python";

struct clauses
{
    bool subscript;
    bool looped;
    bool conditional;
    bool broken;
};

bool plain_name(const token &one)
{
    return one.kind == token_kind::name && !listed(python_keywords, name_of(one));
}

bool plain_target(const std::vector<token> &tokens, std::size_t loop)
{
    return plain_name(tokens[loop + 1]) && tokens[loop + 2].kind == token_kind::kw_in;
}

bool parts_target(token_kind kind)
{
    return kind == token_kind::comma || kind == token_kind::dot || opens_group(kind);
}

bool reaches_in(const std::vector<token> &tokens, std::size_t at)
{
    std::size_t depth = 0;
    for(; tokens[at].kind != token_kind::end && !(closes_group(tokens[at].kind) && depth == 0); ++at)
    {
        if(tokens[at].kind == token_kind::kw_in && depth == 0)
            return true;
        if(opens_group(tokens[at].kind))
            ++depth;
        else if(closes_group(tokens[at].kind))
            --depth;
    }
    return false;
}

// A target of more than one name holds a separator, a member, a subscript or a group ahead of the `in`.
bool unpacks(const std::vector<token> &tokens, std::size_t at)
{
    if(!plain_name(tokens[at]) && !opens_group(tokens[at].kind) && tokens[at].kind != token_kind::star)
        return false;
    while(plain_name(tokens[at]) || tokens[at].kind == token_kind::star)
        ++at;
    return parts_target(tokens[at].kind) && reaches_in(tokens, at);
}

bool ends_value(token_kind kind)
{
    constexpr token_kind ends[] = {token_kind::number,  token_kind::string,   token_kind::name,   token_kind::kw_true,
                                   token_kind::kw_none, token_kind::kw_false, token_kind::rparen, token_kind::rbracket};
    return std::ranges::find(ends, kind) != std::ranges::end(ends);
}

// Python's grammar takes no bare conditional as the iterable or as a condition, so an `else` beside the `for` has no `if`.
bool misplaced(clauses &here, const std::vector<token> &tokens, std::size_t at)
{
    const token_kind kind = tokens[at].kind;
    if(kind == token_kind::comma || kind == token_kind::assign || (kind == token_kind::kw_else && !here.conditional)
       || (kind == token_kind::kw_if && here.conditional))
        here.broken = true;
    if(kind == token_kind::kw_for)
    {
        const bool admitted = !here.subscript && !here.conditional && !here.broken && plain_target(tokens, at);
        here                = clauses{false, true, false, false};
        return !admitted;
    }
    if(!here.looped && (kind == token_kind::kw_if || kind == token_kind::kw_else))
        here.conditional = kind == token_kind::kw_if;
    return here.looped && here.broken;
}

std::optional<std::string_view> braced_comprehension(std::string_view after)
{
    const std::vector<token> tokens = tokenize(after, past_unread_literal::read_on);
    if(std::ranges::find(tokens, token_kind::error, &token::kind) != tokens.end())
        return std::nullopt;
    std::size_t depth = 0;
    for(const token &one : tokens)
    {
        if(one.kind == token_kind::kw_for && depth == 0)
            return braced;
        if(closes_group(one.kind) && depth == 0)
            return std::nullopt;
        if(opens_group(one.kind))
            ++depth;
        else if(closes_group(one.kind))
            --depth;
    }
    return std::nullopt;
}

}

comprehension_forms::comprehension_forms()
    : m_paired(true), m_groups()
{
}

std::optional<std::string_view> comprehension_forms::read(const std::vector<token> &tokens, std::size_t at)
{
    const token_kind kind = tokens[at].kind;
    if(closes_group(kind))
        m_paired = m_paired && !m_groups.empty() && pairs(m_groups.back().opener, kind);
    if(opens_group(kind))
        m_groups.push_back(group{kind, false});
    else if(closes_group(kind) && m_paired)
        m_groups.pop_back();
    return kind == token_kind::kw_for && m_paired ? opened(tokens, at + 1) : std::nullopt;
}

std::optional<std::string_view> comprehension_forms::opened(const std::vector<token> &tokens, std::size_t target)
{
    if(m_groups.empty() || m_groups.back().opener != token_kind::lbracket)
        return generator;
    if(m_groups.back().looped)
        return nested;
    m_groups.back().looped = true;
    return unpacks(tokens, target) ? std::optional<std::string_view>(unpacking) : std::nullopt;
}

std::optional<std::string_view> unread_brace(const token &one, std::string_view source)
{
    if(one.kind != token_kind::unsupported || one.text != "{") return std::nullopt;
    return braced_comprehension(source.substr(static_cast<std::size_t>(one.text.data() - source.data()) + 1));
}

std::optional<std::size_t> malformed_comprehension(const std::vector<token> &tokens)
{
    std::vector<clauses> open;
    for(std::size_t at = 0; at < tokens.size(); ++at)
    {
        const token_kind kind = tokens[at].kind;
        if(opens_group(kind))
            open.push_back(clauses{kind == token_kind::lbracket && at > 0 && ends_value(tokens[at - 1].kind), false, false, false});
        else if(closes_group(kind) && !open.empty())
            open.pop_back();
        else if(!open.empty() && misplaced(open.back(), tokens, at))
            return at;
    }
    return std::nullopt;
}

}
