#include "lexer.h"
#include "eval_parser.h"
#include "scope_chain.h"
#include "python_space.h"
#include "identifier_text.h"
#include "reference_names.h"
#include "eval_truth_operand.h"
#include "substitution_detail.h"

#include "meios/xacro/eval_scope.h"

#include <string>
#include <cstddef>
#include <optional>
#include <algorithm>
#include <string_view>

namespace meios::detail
{
namespace
{

// A token that cannot continue an operand of `not` or a condition, so a name before it is the whole operand.
constexpr token_kind operand_ends[] = {token_kind::end,     token_kind::kw_and, token_kind::kw_or,    token_kind::kw_if,
                                       token_kind::kw_else, token_kind::rparen, token_kind::rbracket, token_kind::comma};

bool ends_operand(token_kind kind)
{
    return std::ranges::find(operand_ends, kind) != std::ranges::end(operand_ends);
}

}

std::optional<bool> namespace_truth(const eval_scope &scope, std::string_view name)
{
    const std::optional<std::size_t> table = chain_access::namespace_table(scope, chain_access::cursor(scope), name);
    if(table)
        return chain_access::holds_names(scope, *table);
    if(!scope.contains(name) && listed(global_namespaces, name))
        return true;
    return std::nullopt;
}

std::optional<bool> truth_operand(parser &p)
{
    if(!p.at(token_kind::name) || !ends_operand(p.tokens[p.pos + 1].kind))
        return std::nullopt;
    const std::optional<bool> truth = namespace_truth(p.scope, name_of(p.peek()));
    if(truth)
        ++p.pos;
    return truth;
}

std::optional<bool> condition_namespace_truth(const eval_scope &scope, std::string_view condition)
{
    const std::optional<std::string_view> inner = exact_expression(trim(condition));
    if(!inner)
        return std::nullopt;
    const std::optional<std::string> name = read_spelling(python_stripped(*inner));
    return name ? namespace_truth(scope, *name) : std::nullopt;
}

}
