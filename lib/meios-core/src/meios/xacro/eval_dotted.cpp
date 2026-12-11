#include "lexer.h"
#include "eval_split.h"
#include "eval_parser.h"
#include "eval_constants.h"
#include "reference_names.h"
#include "eval_numeric_ops.h"
#include "eval_xacro_helpers.h"

#include "meios/xacro/value.h"
#include "meios/xacro/eval_scope.h"
#include "meios/xacro/value_render.h"
#include "meios/xacro/scope_namespace.h"

#include "meios/xacro/detail/text_form.h"
#include "meios/xacro/detail/scope_read.h"

#include "meios/detail/article.h"

#include <span>
#include <string>
#include <optional>
#include <algorithm>
#include <string_view>

namespace meios::detail
{
namespace
{

value refuse_dotted(parser &p)
{
    return p.fail_unsupported("dotted access in an expression — use eval-python");
}

// These names refuse rather than reading the key beneath them, because xacro answers each with the mapping wrapper's
// own operation, as tests/golden/oracle/collisions.cases records.
constexpr std::string_view colliding[] = { "clear",      "copy",   "fromkeys", "get",
                                           "items",      "keys",   "pop",      "popitem",
                                           "setdefault", "update", "values" };

constexpr std::string_view views[] = { "items", "keys", "values" };

bool collides(std::string_view member)
{
    return std::ranges::find(colliding, member) != std::ranges::end(colliding);
}

// Named alone, the operation is a bound method with no text form. Called, a view does not name eval-python, which
// writes no view as text either, though it tests membership in one; any other operation is Python's to answer.
value refuse_operation(parser &p, std::string_view member)
{
    const std::string key = "['" + std::string(member) + "']";
    if(!p.at(token_kind::lparen))
        return p.fail(named_without_text(member, "a mapping operation") + "; a key of that name reads as " + key);
    const std::string message = "'" + std::string(member) + "' names a mapping operation rather than a key — write it as " + key;
    if(std::ranges::find(views, member) != std::ranges::end(views))
        return p.fail_unsupported(message);
    return p.fail_unsupported(message + " — use eval-python");
}

// Text, not privilege: the origin mark does not gate this, because a string carries the same
// operation whether a document produced it or an author wrote it. One operation is admitted by
// name, and no other member spelling on a string yields anything at all.
value string_member(parser &p, const std::string &text, std::string_view member)
{
    if(member == "split" && p.at(token_kind::lparen))
        return parse_split(p, text);
    return p.fail_unsupported("a string answers no member '" + std::string(member)
                              + "' here — use eval-python");
}

}

std::span<const std::string_view> colliding_members()
{
    return colliding;
}

// The origin mark is the whole gate: a mapping an author wrote never gains the member path a loaded one has. A name the
// mapping wrapper carries, or one with a leading double underscore, refuses rather than returning the key beneath it,
// because xacro answers both from the wrapper itself.
value member_of(parser &p, const value &base, std::string_view member)
{
    const level_guard level(p);
    if(!level.admitted())
        return value{};
    if(base.kind() == value_kind::string)
        return string_member(p, *base.text(), member);
    if(!base.from_yaml())
        return p.fail_unsupported("dotted access '." + std::string(member)
                                  + "' on a value that is not an auxiliary document"
                                    " — use eval-python");
    if(base.kind() != value_kind::mapping)
        return p.fail(with_article(kind_name(base.kind())) + " has no member '" + std::string(member) + '\'');
    if(member.starts_with("__"))
        return p.fail_unsupported("a member written with a leading '__' reaches the object "
                                  "protocol rather than the document — use eval-python");
    if(collides(member))
        return refuse_operation(p, member);
    p.exercised(evaluator_construct::dotted_member);
    return index_into(p, base, value{ std::string(member) });
}

value parse_member(parser &p, const value &base)
{
    if(!p.at(token_kind::name))
        return refuse_dotted(p);
    const std::string_view member = name_of(p.peek());
    ++p.pos;
    return member_of(p, base, member);
}

// An include namespace or a property named math, python or xacro shadows that global namespace, as in xacro. Any other
// head naming nothing in scope refuses by name rather than meaning something here other than it does in xacro.
value parse_dotted(parser &p, std::string_view head)
{
    if(!p.at(token_kind::name))
        return refuse_dotted(p);
    const std::string_view member = name_of(p.peek());
    ++p.pos;
    if(const std::optional<scope_namespace> space = p.scope.namespace_of(head))
        return namespace_member(p, *space, head, member);
    const name_read bound = read_name(p.scope, head, p.nesting);
    if(bound.failed())
        return p.fail_reported(bound.failure);
    if(bound.bound)
        return member_of(p, *bound.bound, member);
    if(listed(global_heads, head))
        return global_head_member(p, head, member);
    if(head == "xacro" && xacro_helper_named(member))
        return xacro_helper_member(p, member);
    if(p.scope.arguments().contains(head))
        return p.fail(undefined_name(p.scope, head), diagnostic_code::undefined_property);
    return refuse_call_target(p, head, member);
}

}
