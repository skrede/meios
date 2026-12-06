#ifndef HPP_GUARD_MEIOS_XACRO_INVOCATION_FRAME_H
#define HPP_GUARD_MEIOS_XACRO_INVOCATION_FRAME_H

#include "macro_tables.h"

#include "meios/xacro/eval_scope.h"

#include "meios/xacro/detail/table_chain.h"

#include <cstddef>

namespace meios::detail
{

// The call's tables, and every table opened beneath them, are dropped on whichever path the call returns. A plain
// name's tables open over the caller's, which is dynamic scoping; a dotted one's over its namespace's.
class invocation_frame
{
public:
    invocation_frame(eval_scope &scope, std::size_t symbols, macro_chain &macros, std::size_t macro_parent);
    invocation_frame(const invocation_frame &) = delete;
    invocation_frame &operator=(const invocation_frame &) = delete;
    ~invocation_frame();

    std::size_t table() const { return m_table; }

private:
    table_mark m_mark;
    eval_scope &m_scope;
    std::size_t m_table;
    macro_chain &m_macros;
    table_mark m_macro_mark;
};

}

#endif
