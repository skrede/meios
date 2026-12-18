#include "lexer.h"
#include "eval_parser.h"
#include "eval_numeric_ops.h"
#include "eval_truth_operand.h"
#include "eval_namespace_operand.h"

#include "meios/xacro/value.h"

#include <string>
#include <cstddef>
#include <optional>

namespace meios::detail
{
namespace
{

// The evaluator evaluates as it parses and cannot un-evaluate, so taking the first branch means
// rewinding to where the conditional was entered and then jumping to the end its group already
// records — never re-reading the branch that was not taken.
value first_branch(parser &p, std::size_t entry, std::size_t after)
{
    p.pos = entry;
    const value taken = parse_or(p);
    p.pos = after;
    return taken;
}

// The operands a false left makes unread are skipped, and the answer is whether one is to be read.
// They stay out of parse_and and parse_or so the frames the grammar descent nests stay as small.
bool and_continues(parser &p, const value &left)
{
    while(p.accept(token_kind::kw_and))
    {
        if(need_truth(p, left))
            return true;
        p.pos = p.spans.and_operand_end(p.pos);
    }
    return false;
}

bool or_continues(parser &p, const value &left)
{
    while(p.accept(token_kind::kw_or))
    {
        if(!need_truth(p, left))
            return true;
        p.pos = p.spans.or_operand_end(p.pos);
    }
    return false;
}

}

value parse_and(parser &p)
{
    const level_guard level(p);
    if(!level.admitted()) return value{};
    value left;
    do
    {
        if(!namespace_joint(p, token_kind::kw_and, left))
            left = parse_not(p);
    } while(and_continues(p, left));
    return left;
}

value parse_or(parser &p)
{
    const level_guard level(p);
    if(!level.admitted()) return value{};
    value left;
    do
    {
        if(!namespace_joint(p, token_kind::kw_or, left))
            left = parse_and(p);
    } while(or_continues(p, left));
    return left;
}

value parse_ternary(parser &p)
{
    const level_guard level(p);
    if(!level.admitted()) return value{};
    const std::size_t entry = p.pos;
    const std::size_t conditional = p.spans.conditional_at(entry);
    if(conditional == entry) return parse_or(p);
    const std::size_t after = p.spans.group_end(entry);
    p.pos = conditional + 1;
    const std::optional<bool> bare = condition_operand(p);
    const value condition = bare ? value{ *bare } : parse_or(p);
    if(!p.accept(token_kind::kw_else)) return p.fail(std::string(missing_else));
    if(!p.ok) return value{};
    const bool taken = need_truth(p, condition);
    if(!p.ok) return value{};
    return taken ? first_branch(p, entry, after) : parse_ternary(p);
}

}
