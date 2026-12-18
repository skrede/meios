#include "eval_parser.h"
#include "eval_builtins.h"
#include "eval_equality.h"
#include "eval_keys_view.h"
#include "weighted_level.h"
#include "reference_names.h"
#include "eval_numeric_ops.h"
#include "eval_timestamp_use.h"
#include "eval_call_arguments.h"
#include "eval_collection_text.h"

#include "meios/xacro/value.h"
#include "meios/xacro/eval_scope.h"

#include "meios/detail/utf8.h"

#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <optional>
#include <string_view>

namespace meios::detail
{
namespace
{

constexpr std::string_view builtins[] = {"len", "str", "list"};

constexpr std::string_view parameters[] = {"object"};

value length_of(parser &p, const value &one)
{
    if(const std::optional<std::string> text = one.text())
        return admits_reading_of(p, text->size()) ? value{static_cast<std::int64_t>(code_points(*text))} : value{};
    if(holds_container(one))
        return value{static_cast<std::int64_t>(one.size())};
    if(one.kind() == value_kind::timestamp)
        return refuse_timestamp_misuse(p, "len() of");
    return p.fail("len counts the characters of text or the elements of a collection, not " + named_kind(one));
}

value text_of(parser &p, const value &one)
{
    const std::optional<std::string> written = python_text(p, one, "str of ");
    if(!written)
        return value{};
    return holds_container(one) ? value{*written} : text_result(p, *written);
}

value characters_of(parser &p, const std::string &text)
{
    const std::size_t count = code_points(text);
    if(!p.session.charge_elements(count, p.log, p.anchor) || !p.session.charge_bytes(text.size(), p.log, p.anchor))
    {
        p.refuse_exhausted();
        return value{};
    }
    std::vector<value> items;
    items.reserve(count);
    for(std::size_t at = 0; at < text.size(); at += decode_utf8(text, at).length)
        items.push_back(value{text.substr(at, decode_utf8(text, at).length)});
    return value::make_sequence(std::move(items));
}

value elements_of(parser &p, const value &one)
{
    if(!p.session.charge_elements(one.size(), p.log, p.anchor))
        p.refuse_exhausted();
    std::vector<value> items;
    for(std::size_t at = 0; p.ok && at < one.size(); ++at)
    {
        items.push_back(*one.at(at));
        admits_stored_bytes(p, items.back());
    }
    return p.ok ? value::make_sequence(std::move(items)) : value{};
}

value answer(parser &p, std::string_view name, const std::optional<value> &one)
{
    if(name == "len")
        return one ? length_of(p, *one) : p.fail("len needs an argument");
    if(name == "str")
        return one ? text_of(p, *one) : value{std::string()};
    return one ? list_of(p, *one) : value::make_sequence({});
}

value answered(parser &p, std::string_view name, const std::optional<call_arguments> &given)
{
    if(!given)
        return value{};
    if(name != "str" && !given->keywords.empty())
        return p.fail(std::string(name) + " takes its argument by position, not as '" + given->keywords.front().first + "'");
    const std::optional<bound_arguments> bound = bound_parameters(p, *given, parameters, name);
    return bound ? answer(p, name, bound->front()) : value{};
}

// Asked without reading what is bound, which may be a deferred text.
bool shadowed(const eval_scope &scope, std::string_view name)
{
    return scope.contains(name) || scope.namespace_of(name);
}

value refuse_shadowed(parser &p, std::string_view name)
{
    return p.fail("'" + std::string(name) + "' is bound to a value here, which is not a function to call");
}

}

value list_of(parser &p, const value &one)
{
    if(one.kind() == value_kind::string)
        return characters_of(p, *one.text());
    if(one.kind() == value_kind::sequence)
        return elements_of(p, one);
    if(one.kind() == value_kind::timestamp)
        return refuse_timestamp_misuse(p, "list() of");
    if(one.kind() != value_kind::mapping)
        return p.fail("list takes the characters of text or the elements of a collection, not " + named_kind(one));
    std::optional<std::vector<value>> keys = keys_of(p, one);
    return keys ? value::make_sequence(std::move(*keys)) : value{};
}

bool builtin_named(std::string_view name)
{
    return listed(builtins, name);
}

value builtin_call(parser &p, std::string_view name)
{
    const weighted_level_guard levels(p, call_level_cost);
    if(!levels.admitted())
        return value{};
    if(shadowed(p.scope, name))
        return refuse_shadowed(p, name);
    return answered(p, name, read_call_arguments(p, name));
}

}
