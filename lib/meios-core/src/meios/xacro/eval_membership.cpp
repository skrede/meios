#include "lexer.h"
#include "eval_parser.h"
#include "token_groups.h"
#include "eval_equality.h"
#include "eval_keys_view.h"
#include "eval_membership.h"
#include "eval_numeric_ops.h"
#include "eval_timestamp_use.h"

#include "meios/xacro/value.h"
#include "meios/xacro/value_render.h"

#include "meios/detail/article.h"

#include <string>
#include <cstddef>
#include <optional>

namespace meios::detail
{
namespace
{

// Containment is by bytes, where xacro counts code points; the two agree over the ASCII text
// every measured description carries, and the empty needle is contained in every string.
value substring_of(parser &p, const value &needle, const std::string &haystack)
{
    const std::optional<std::string> text = needle.text();
    if(!text)
        return p.fail("only a string is contained in a string, not " + named_kind(needle));
    if(!admits_search_of(p, haystack.size(), text->size()))
        return value{};
    p.exercised(evaluator_construct::string_membership);
    return value{ haystack.find(*text) != std::string::npos };
}

bool parts_operands(token_kind kind)
{
    return kind == token_kind::comma || kind == token_kind::colon || kind == token_kind::kw_and || kind == token_kind::kw_or
        || kind == token_kind::kw_if || kind == token_kind::kw_else;
}

bool opens_iterable(const parser &p, std::size_t at)
{
    return p.tokens[at].kind == token_kind::kw_in && at > 1 && p.tokens[at - 2].kind == token_kind::kw_for;
}

// Reads back from the end of the haystack, so the test's own `in` is the first link met and a second one is the chain.
bool ends_a_chain(const parser &p)
{
    std::size_t links = 0;
    std::size_t inside = 0;
    for(std::size_t at = p.pos; at > 0 && links < 2; --at)
    {
        const token_kind kind = p.tokens[at - 1].kind;
        if(inside == 0 && (opens_group(kind) || parts_operands(kind) || opens_iterable(p, at - 1)))
            return false;
        if(closes_group(kind))
            ++inside;
        else if(opens_group(kind))
            --inside;
        else if(inside == 0 && (kind == token_kind::kw_in || is_comparison(kind)))
            ++links;
    }
    return links == 2;
}

// Python chains a membership test and a relational operator as one comparison (`a in b == c` means
// `(a in b) and (b == c)`), where they sit at separate precedence levels here. Either reading puts a boolean on one side
// of a membership test. A mapping, a string and a boolean refuse it there; a list would answer, so a list refuses the chain.
value element_of(parser &p, const value &needle, const value &haystack)
{
    if(ends_a_chain(p))
        return p.fail_unsupported("a membership test in a chain of comparisons — use eval-python");
    if(haystack.is_keys_view() && holds_container(needle))
        return p.fail(named_kind(needle) + " is not a key here");
    if(!haystack.is_keys_view())
        p.exercised(evaluator_construct::sequence_membership);
    bool found = false;
    for(std::size_t i = 0; p.ok && !found && i < haystack.size(); ++i)
        found = python_equal(p, needle, *haystack.at(i));
    return value{ found };
}

value contained_in(parser &p, const value &needle, const value &haystack)
{
    if(haystack.kind() == value_kind::string)
        return substring_of(p, needle, *haystack.text());
    if(haystack.kind() == value_kind::sequence)
        return element_of(p, needle, haystack);
    if(haystack.kind() == value_kind::timestamp)
        return refuse_timestamp_misuse(p, "membership in");
    if(haystack.kind() != value_kind::mapping)
        return p.fail_unsupported("membership against " + with_article(kind_name(haystack.kind())) + " — use eval-python");
    // No mapping can hold a date: scalar_key has no kind for one, and a document that writes one as a key is refused.
    if(needle.kind() == value_kind::timestamp)
        return value{ false };
    const std::optional<std::string> name = needle.text();
    if(!name)
        return p.fail(named_kind(needle) + " is not a key here");
    return value{ haystack.at(*name).has_value() };
}

std::optional<bool> accept_membership(parser &p)
{
    if(p.accept(token_kind::kw_in))
        return false;
    if(!p.at(token_kind::kw_not) || p.tokens[p.pos + 1].kind != token_kind::kw_in)
        return std::nullopt;
    p.pos += 2;
    return true;
}

value negated_if(const value &tested, bool negated)
{
    const std::optional<bool> flag = tested.boolean();
    return negated && flag ? value{ !*flag } : tested;
}

}

bool compare_null(parser &p, token_kind op, const value &a, const value &b)
{
    if(op != token_kind::equal_equal && op != token_kind::not_equal)
    {
        need_double(p, a.kind() == value_kind::null ? a : b);
        return false;
    }
    const bool same = a.kind() == b.kind();
    return op == token_kind::equal_equal ? same : !same;
}

// Only identity with None is fixed by the language; any other identity depends on how the interpreter shares objects.
bool identical(parser &p, bool negated, const value &a, const value &b)
{
    if(b.kind() != value_kind::null)
    {
        p.fail_unsupported("an identity test against anything but None — use eval-python");
        return false;
    }
    return (a.kind() == value_kind::null) != negated;
}

value parse_membership(parser &p)
{
    const level_guard level(p);
    if(!level.admitted())
        return value{};
    value left = parse_comparison(p);
    for(std::optional<bool> negated = accept_membership(p); negated; negated = accept_membership(p))
        left = negated_if(contained_in(p, left, parse_comparison(p)), *negated);
    return left;
}

}
