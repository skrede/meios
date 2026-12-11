#include "lexer.h"
#include "eval_parser.h"
#include "scope_chain.h"
#include "python_space.h"
#include "identifier_text.h"
#include "reference_names.h"
#include "eval_truth_operand.h"
#include "substitution_detail.h"
#include "eval_namespace_operand.h"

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

// Python's tokenizer allows a space, a tab or a form feed on either side of a dot.
std::optional<std::string> segment_name(std::string_view segment)
{
    const std::size_t first = segment.find_first_not_of(" \t\f");
    if(first == std::string_view::npos)
        return std::nullopt;
    return read_spelling(segment.substr(first, segment.find_last_not_of(" \t\f") + 1 - first));
}

// Each segment of a dotted spelling names a namespace inside the one before, the first one in scope.
std::optional<std::size_t> dotted_table(const eval_scope &scope, std::string_view spelling)
{
    std::optional<std::size_t> table = chain_access::cursor(scope);
    for(std::size_t from = 0; table;)
    {
        const std::size_t dot                 = std::min(spelling.find('.', from), spelling.size());
        const std::optional<std::string> name = segment_name(spelling.substr(from, dot - from));
        if(!name)
            return std::nullopt;
        table = chain_access::namespace_table(scope, *table, *name);
        if(dot == spelling.size())
            return table;
        from = dot + 1;
    }
    return std::nullopt;
}

std::optional<bool> taken_run(parser &p, std::size_t end, bool whole)
{
    if(end == p.pos || !whole)
        return std::nullopt;
    const std::optional<namespace_run> run = namespace_run_at(p, p.pos, end);
    if(!run)
        return std::nullopt;
    p.pos = end;
    return run_truth(p.scope, *run);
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
    const std::size_t end = run_end(p, p.pos);
    return taken_run(p, end, ends_operand(p.tokens[end].kind));
}

std::optional<bool> condition_operand(parser &p)
{
    const std::size_t end = run_end(p, p.pos);
    return taken_run(p, end, p.tokens[end].kind == token_kind::kw_else);
}

std::optional<bool> condition_namespace_truth(const eval_scope &scope, std::string_view condition)
{
    const std::optional<std::string_view> inner = exact_expression(trim(condition));
    if(!inner)
        return std::nullopt;
    const std::string_view spelling = python_stripped(*inner);
    if(const std::optional<std::size_t> table = dotted_table(scope, spelling))
        return chain_access::holds_names(scope, *table);
    const std::optional<std::string> name = read_spelling(spelling);
    return name ? namespace_truth(scope, *name) : std::nullopt;
}

}
