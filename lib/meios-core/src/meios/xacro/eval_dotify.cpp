#include "eval_parser.h"
#include "eval_xacro_helpers.h"

#include "meios/xacro/value.h"
#include "meios/xacro/value_render.h"

#include "meios/detail/article.h"

#include <vector>
#include <cstddef>
#include <utility>

namespace meios::detail
{
namespace
{

value marked(parser &p, const value &one);

value marked_items(parser &p, const value &one)
{
    std::vector<value> items;
    for(std::size_t at = 0; at < one.size() && p.ok; ++at)
        items.push_back(marked(p, *one.at(at)));
    return value::make_sequence(std::move(items)).with_yaml_origin();
}

value marked_entries(parser &p, const value &one)
{
    std::vector<value::entry> entries;
    for(std::size_t at = 0; at < one.size() && p.ok; ++at)
        entries.emplace_back(*one.key_at(at), marked(p, *one.at(at)));
    return value::make_mapping(std::move(entries)).with_yaml_origin();
}

// A loaded document marks every container it holds, so marking each level here keeps the member path open at any
// depth. Each level is charged as an expression level, which bounds a value nested through a chain of properties.
value marked(parser &p, const value &one)
{
    const level_guard level(p);
    if(!level.admitted())
        return value{};
    if(one.from_yaml() || one.is_keys_view())
        return one;
    if(one.kind() == value_kind::mapping)
        return marked_entries(p, one);
    if(one.kind() == value_kind::sequence)
        return marked_items(p, one);
    return one;
}

}

value dotted_mapping(parser &p, const value &argument)
{
    if(argument.kind() != value_kind::mapping)
        return p.fail("dotify reads a mapping, not " + with_article(kind_name(argument.kind())));
    const value result = marked(p, argument);
    return p.ok ? result : value{};
}

}
