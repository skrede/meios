#include "lexer.h"
#include "eval_parser.h"
#include "eval_equality.h"
#include "eval_membership.h"
#include "eval_numeric_ops.h"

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
        return p.fail("only a string is contained in a string, not " + with_article(kind_name(needle.kind())));
    p.exercised(evaluator_construct::string_membership);
    return value{ haystack.find(*text) != std::string::npos };
}

value element_of(parser &p, const value &needle, const value &haystack)
{
    bool found = false;
    for(std::size_t i = 0; p.ok && !found && i < haystack.size(); ++i)
        found = python_equal(p, needle, *haystack.at(i));
    return value{ found };
}

// Python chains a membership test and a relational operator as one comparison (`a in b == c` means
// `(a in b) and (b == c)`), where they sit at separate precedence levels here. Either reading puts a boolean on one side
// of a membership test, which is neither a mapping key nor a substring, so a mixed run always refuses.
value contained_in(parser &p, const value &needle, const value &haystack)
{
    if(haystack.kind() == value_kind::string)
        return substring_of(p, needle, *haystack.text());
    if(haystack.kind() == value_kind::sequence)
        return element_of(p, needle, haystack);
    if(haystack.kind() != value_kind::mapping)
        return p.fail_unsupported("membership against " + with_article(kind_name(haystack.kind())) + " — use eval-python");
    const std::optional<std::string> name = needle.text();
    if(!name)
        return p.fail(with_article(kind_name(needle.kind())) + " is not a key here");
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
