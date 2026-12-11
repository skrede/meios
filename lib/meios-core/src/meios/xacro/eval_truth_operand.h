#ifndef HPP_GUARD_MEIOS_XACRO_EVAL_TRUTH_OPERAND_H
#define HPP_GUARD_MEIOS_XACRO_EVAL_TRUTH_OPERAND_H

#include "meios/xacro/eval_scope.h"

#include <optional>
#include <string_view>

namespace meios::detail
{

struct parser;

// A namespace has no value, only a truth: an include namespace is true when it binds at least one
// name, and math, python and xacro, which xacro's global table always fills, are true. Nothing
// answers for a name a property binds, so a property shadows a namespace here as everywhere.
std::optional<bool> namespace_truth(const eval_scope &scope, std::string_view name);

// Consumes the operand of `not` and answers its truth only when it is a run of names joined by dots
// that names a namespace.
std::optional<bool> truth_operand(parser &p);

// The same for a conditional's condition, which such a run is the whole of only when `else` follows it.
std::optional<bool> condition_operand(parser &p);

// The truth of a condition written as exactly one expression that is such a run.
std::optional<bool> condition_namespace_truth(const eval_scope &scope, std::string_view condition);

}

#endif
