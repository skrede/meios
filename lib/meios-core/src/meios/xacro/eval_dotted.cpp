#include "lexer.h"
#include "eval_parser.h"
#include "eval_constants.h"
#include "reference_names.h"
#include "eval_numeric_ops.h"

#include "meios/xacro/value.h"
#include "meios/xacro/eval_scope.h"
#include "meios/xacro/value_render.h"
#include "meios/xacro/scope_namespace.h"

#include "meios/xacro/detail/text_form.h"
#include "meios/xacro/detail/scope_read.h"

#include "meios/detail/article.h"

#include <span>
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

value refuse_dotted(parser &p)
{
    return p.fail_unsupported("dotted access in an expression — use eval-python");
}

// These names refuse rather than reading the key beneath them, because xacro answers each with the mapping wrapper's
// own operation, as tests/golden/oracle/collisions.cases records.
constexpr std::string_view colliding[] = { "clear",      "copy",   "fromkeys", "get",
                                           "items",      "keys",   "pop",      "popitem",
                                           "setdefault", "update", "values" };

bool collides(std::string_view member)
{
    return std::ranges::find(colliding, member) != std::ranges::end(colliding);
}

// Named alone, the operation is a bound method with no text form; called, it is Python's to answer.
value refuse_operation(parser &p, std::string_view member)
{
    const std::string key = "['" + std::string(member) + "']";
    if(!p.at(token_kind::lparen))
        return p.fail(named_without_text(member, "a mapping operation") + "; a key of that name reads as " + key);
    return p.fail_unsupported("'" + std::string(member) + "' names a mapping operation rather than a key — write it as " + key + " — use eval-python");
}

bool push_field(parser &p, std::vector<value> &fields, std::string text)
{
    if(!admits_element(p))
        return false;
    fields.push_back(text_result(p, std::move(text)));
    return p.ok;
}

// The separator form splits on every occurrence and keeps the field between two adjacent
// separators and at either end, so the field count is one more than the separator count. The
// no-argument form collapses runs of whitespace instead, which is a different algorithm.
value split_text(parser &p, const std::string &text, const std::string &separator)
{
    std::vector<value> fields;
    std::size_t at = 0;
    for(std::size_t found = text.find(separator); found != std::string::npos;
        found = text.find(separator, at))
    {
        if(!push_field(p, fields, text.substr(at, found - at)))
            return value{};
        at = found + separator.size();
    }
    if(!push_field(p, fields, text.substr(at)))
        return value{};
    p.exercised(evaluator_construct::named_split);
    return value::make_sequence(std::move(fields));
}

value parse_split(parser &p, const std::string &text)
{
    p.accept(token_kind::lparen);
    if(p.at(token_kind::rparen))
        return p.fail_unsupported("split with no separator collapses whitespace — write the "
                                  "separator, as split(' ') — use eval-python");
    const value argument = parse_ternary(p);
    if(!p.ok)
        return value{};
    if(!p.accept(token_kind::rparen))
        return p.fail_unsupported("split takes one separator here — use eval-python");
    const std::optional<std::string> separator = argument.text();
    if(!separator)
        return p.fail("the separator must be text, not " + with_article(kind_name(argument.kind())));
    if(separator->empty())
        return p.fail("an empty separator does not split a string");
    return split_text(p, text, *separator);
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

// An include namespace is looked up first, so one named xacro shadows the load_yaml helper, and a property named math
// or python shadows that global namespace. Any other head naming nothing in scope refuses by name rather than meaning
// something here other than it does in xacro.
value parse_dotted(parser &p, std::string_view head)
{
    if(!p.at(token_kind::name))
        return refuse_dotted(p);
    const std::string_view member = name_of(p.peek());
    ++p.pos;
    if(const std::optional<scope_namespace> space = p.scope.namespace_of(head))
        return namespace_member(p, *space, head, member);
    if(head == "xacro" && member == "load_yaml")
        return parse_load_yaml(p);
    const name_read bound = read_name(p.scope, head, p.nesting);
    if(bound.failed())
        return p.fail_reported(bound.failure);
    if(bound.bound)
        return member_of(p, *bound.bound, member);
    if(listed(global_heads, head))
        return global_head_member(p, head, member);
    if(p.scope.arguments().contains(head))
        return p.fail(undefined_name(p.scope, head), diagnostic_code::undefined_property);
    return refuse_call_target(p, head, member);
}

}
