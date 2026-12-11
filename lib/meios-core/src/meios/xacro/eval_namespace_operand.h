#ifndef HPP_GUARD_MEIOS_XACRO_EVAL_NAMESPACE_OPERAND_H
#define HPP_GUARD_MEIOS_XACRO_EVAL_NAMESPACE_OPERAND_H

#include "lexer.h"

#include "meios/xacro/value.h"
#include "meios/xacro/eval_scope.h"

#include <cstddef>
#include <optional>

namespace meios::detail
{

struct parser;

// A run of names joined by dots that names a namespace. An include namespace is known by its table,
// so two runs naming one namespace hold one table; math, python and xacro have no table here.
struct namespace_run
{
    std::optional<std::size_t> table;
    std::size_t end;
};

// A token that cannot continue an operand, so a run before it is the whole operand.
bool ends_operand(token_kind kind);

// The token after the `name(.name)*` run starting at `at`; `at` itself when no name stands there.
std::size_t run_end(const parser &p, std::size_t at);

// The namespace the run from `at` to `end` names, evaluating nothing; nothing when a segment is not a
// namespace or a property shadows the head.
std::optional<namespace_run> namespace_run_at(const parser &p, std::size_t at, std::size_t end);

bool run_truth(const eval_scope &scope, const namespace_run &run);

// Python's `and` and `or` yield an operand, not a truth. A namespace run directly before `joint` is
// consumed only when its truth carries the chain on, leaving that truth in `operand`; one that would
// be the result is left unread, so its read refuses it as having no text form.
bool namespace_joint(parser &p, token_kind joint, value &operand);

// An operand naming an include namespace directly before an equality or ordering operator, or after
// one and ending the operand.
bool namespace_comparand_at(const parser &p, std::size_t at);

// The rest of a comparison chain holding a namespace operand: from the namespace at the parser, or
// from `left` when the operand after the operator at the parser is one; `earlier` is the chain's truth so far.
value namespace_comparison(parser &p);
value namespace_comparison(parser &p, bool earlier, const value &left);

}

#endif
