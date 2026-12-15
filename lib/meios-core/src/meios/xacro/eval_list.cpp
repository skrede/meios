#include "lexer.h"
#include "eval_list.h"
#include "eval_parser.h"
#include "eval_numeric_ops.h"
#include "eval_comprehension.h"

#include "meios/xacro/value.h"

#include <vector>
#include <utility>

namespace meios::detail
{
namespace
{

bool opens_element(parser &p)
{
    return p.ok && !p.at(token_kind::rbracket) && admits_element(p);
}

void keep_element(parser &p, std::vector<value> &items, value &&item)
{
    if(!p.ok || !admits_stored_bytes(p, item) || !admits_container_of(p, item))
        return;
    items.push_back(std::move(item));
    if(!p.accept(token_kind::comma) && !p.at(token_kind::rbracket))
        p.fail("expected ']' to close the list");
}

value closed_list(parser &p, std::vector<value> &&items)
{
    if(!p.ok)
        return value{};
    p.accept(token_kind::rbracket);
    p.exercised(evaluator_construct::list_literal);
    return value::make_sequence(std::move(items));
}

}

value parse_list(parser &p)
{
    const level_guard level(p);
    if(!level.admitted())
        return value{};
    p.accept(token_kind::lbracket);
    if(opens_comprehension(p))
        return parse_comprehension(p);
    std::vector<value> items;
    while(opens_element(p))
        keep_element(p, items, parse_ternary(p));
    return closed_list(p, std::move(items));
}

}
