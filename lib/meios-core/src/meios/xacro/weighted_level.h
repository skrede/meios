#ifndef HPP_GUARD_MEIOS_XACRO_WEIGHTED_LEVEL_H
#define HPP_GUARD_MEIOS_XACRO_WEIGHTED_LEVEL_H

#include "eval_parser.h"

#include <cstddef>

namespace meios::detail
{

// So charged, a call nested in its own arguments to the depth ceiling keeps the ninefold stack headroom on a 512 KiB
// thread that the grammar's own nesting keeps.
inline constexpr std::size_t call_level_cost = 4;

// A level_guard for a construct whose frames cost more stack than one grammar level: it enters `weight` of them, so the
// depth ceiling also bounds how deep the construct nests.
class weighted_level_guard
{
public:
    weighted_level_guard(parser &owner, std::size_t weight)
        : m_parser(owner), m_weight(weight), m_entered(0)
    {
        while(m_entered < m_weight && m_parser.enter_level())
            ++m_entered;
    }

    weighted_level_guard(const weighted_level_guard &) = delete;

    ~weighted_level_guard()
    {
        for(; m_entered > 0; --m_entered)
            m_parser.leave_level();
    }

    bool admitted() const { return m_entered == m_weight; }

private:
    parser &m_parser;
    std::size_t m_weight;
    std::size_t m_entered;
};

}

#endif
