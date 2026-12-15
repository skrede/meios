#include "lexer.h"
#include "eval_parser.h"
#include "eval_numeric_ops.h"
#include "eval_call_arguments.h"

#include "meios/xacro/value.h"

#include "meios/xacro/detail/value_key.h"

#include <string>
#include <vector>
#include <cstddef>
#include <utility>

namespace meios::detail
{
namespace
{

value refuse_shape(parser &p)
{
    return p.fail_unsupported("the mapping constructor takes keyword arguments only, not '"
                              + std::string(p.peek().text) + "' — use eval-python");
}

void keep_entry(parser &p, std::vector<value::entry> &entries, const std::string &name, value &&item)
{
    if(p.ok && admits_stored_bytes(p, item) && admits_container_of(p, item))
        entries.emplace_back(scalar_key(name), std::move(item));
}

// A repeated keyword refuses, because resolving it would render a document xacro refuses to load.
// The repetition is read off the built mapping's own extent rather than searched for, so the
// first-position last-value rule stays the mapping's alone.
value built_or_repeated(parser &p, std::vector<value::entry> entries)
{
    const std::size_t named = entries.size();
    const value built = value::make_mapping(std::move(entries));
    if(built.size() != named)
        return p.fail("a keyword argument is repeated in the mapping constructor");
    p.exercised(evaluator_construct::mapping_literal);
    return built;
}

}

// Leaves what it builds unmarked: an authored mapping has no document behind it, so it has no member path either. Every
// other argument shape refuses rather than being given a meaning that was never measured.
value parse_dict(parser &p)
{
    const level_guard level(p);
    if(!level.admitted())
        return value{};
    p.accept(token_kind::lparen);
    std::vector<value::entry> entries;
    if(!p.at(token_kind::rparen))
        do
        {
            if(!at_keyword(p))
                return refuse_shape(p);
            if(!admits_element(p))
                return value{};
            const std::string name(name_of(p.peek()));
            p.pos += 2;
            keep_entry(p, entries, name, parse_ternary(p));
            if(!p.ok)
                return value{};
        } while(p.accept(token_kind::comma));
    if(!p.accept(token_kind::rparen))
        return p.fail("expected ')' after arguments");
    return built_or_repeated(p, std::move(entries));
}

}
