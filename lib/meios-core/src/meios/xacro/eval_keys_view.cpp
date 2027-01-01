#include "lexer.h"
#include "eval_parser.h"
#include "eval_equality.h"
#include "eval_keys_view.h"
#include "eval_numeric_ops.h"

#include "meios/xacro/value.h"
#include "meios/xacro/value_render.h"

#include "meios/xacro/detail/value_key.h"

#include "meios/detail/article.h"

#include <string>
#include <vector>
#include <cstddef>
#include <utility>
#include <optional>
#include <string_view>

namespace meios::detail
{
namespace
{

value value_of(const scalar_key &key)
{
    switch(key.kind())
    {
        case value_kind::boolean: return value{*key.boolean()};
        case value_kind::integer: return value{*key.integer()};
        case value_kind::real:    return value{*key.real()};
        case value_kind::string:  return value{*key.text()};
        default:                  return value{};
    }
}

bool walkable(const value &one)
{
    return one.kind() == value_kind::string || holds_container(one);
}

}

std::string named_kind(const value &one)
{
    return one.is_keys_view() ? std::string("the result of keys()") : with_article(kind_name(one.kind()));
}

std::optional<std::vector<value>> keys_of(parser &p, const value &mapping)
{
    if(!p.session.charge_elements(mapping.size(), p.log, p.anchor))
        p.refuse_exhausted();
    std::vector<value> keys;
    for(std::size_t at = 0; p.ok && at < mapping.size(); ++at)
    {
        keys.push_back(value_of(*mapping.key_at(at)));
        admits_stored_bytes(p, keys.back());
    }
    return p.ok ? std::optional<std::vector<value>>(std::move(keys)) : std::nullopt;
}

value parse_keys(parser &p, const value &mapping)
{
    p.accept(token_kind::lparen);
    if(!p.accept(token_kind::rparen))
        return p.fail("keys() takes no argument");
    std::optional<std::vector<value>> keys = keys_of(p, mapping);
    return keys ? value::make_keys_view(std::move(*keys)) : value{};
}

// Python's view answers these two; it has no other member a description can name.
value refuse_view_member(parser &p, std::string_view member)
{
    const std::string spelling(member);
    if(member == "isdisjoint" || member == "mapping")
        return p.fail_unsupported("the member '" + spelling + "' of the result of keys() is not read by the built-in evaluator — use eval-python");
    return p.fail("the result of keys() has no member '" + spelling + "'");
}

// Python answers a set for a view beside anything it can walk, on either side, under '-', '&', '|' and '^'.
value refuse_view_operator(parser &p, const value &a, const value &b, std::string_view spelling)
{
    const std::string quoted = "'" + std::string(spelling) + "'";
    if(walkable(a) && walkable(b))
        return p.fail_unsupported(quoted + " beside the result of keys() makes a set, which the built-in evaluator does not read — use eval-python");
    const std::string other = named_kind(a.is_keys_view() ? b : a);
    if(spelling == "-")
        return p.fail("the result of keys() has no difference from " + other);
    return p.fail(quoted + " takes the result of keys() beside a collection, not beside " + other);
}

}
