#ifndef HPP_GUARD_MEIOS_XACRO_SCOPE_READ_H
#define HPP_GUARD_MEIOS_XACRO_SCOPE_READ_H

#include "meios/xacro/detail/scope_entry.h"

#include "meios/xacro/eval_scope.h"
#include "meios/xacro/scope_namespace.h"

#include <cstddef>
#include <string_view>

namespace meios::detail
{

// Unlike lookup, it tells an unbound name from one whose deferred text refused, so a refusal that already reported
// itself propagates. A read from inside a parser carries that parser's live nesting.
inline name_read read_name(const eval_scope &scope, std::string_view name, std::size_t carried)
{
    return scope.m_chain.read(scope.m_chain.cursor(), name, carried);
}

// A member the namespace lacks is read from the tables it falls through to, and a deferred one
// evaluates in the table that holds it.
inline name_read read_member(const eval_scope &scope, const scope_namespace &space, std::string_view name,
                             std::size_t carried)
{
    return scope.m_chain.read_in(space.m_entry, name, carried);
}

}

#endif
