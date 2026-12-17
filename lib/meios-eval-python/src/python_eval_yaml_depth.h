#ifndef HPP_GUARD_MEIOS_EVAL_PYTHON_EVAL_YAML_DEPTH_H
#define HPP_GUARD_MEIOS_EVAL_PYTHON_EVAL_YAML_DEPTH_H

#include "python_eval_namespace.h"

#include "meios/xacro/eval_failure_kind.h"

#include "meios/xacro/detail/value_node.h"

#include "meios/diagnostic/diagnostic_code.h"

#include <pybind11/embed.h>

#include <string>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <algorithm>
#include <unordered_map>

namespace meios::detail
{

// The levels each node of one parsed document holds, keyed by identity. An alias nests a value deeper than the
// document's text does, so a node met again is admitted with every level it holds and not with its place alone.
class yaml_depths
{
public:
    yaml_depths(yaml_context &ctx, std::string spec)
        : m_ctx(ctx), m_spec(std::move(spec)), m_held()
    {
    }

    void open(std::uintptr_t container, std::size_t around)
    {
        m_held[container] = 1;
        admit(container, around);
    }

    void admit(std::uintptr_t node, std::size_t around)
    {
        if(around + m_held[node] <= container_depth_bound)
            return;
        const pybind11::error_already_set refusal =
                refused_helper(m_ctx, diagnostic_code::expansion_budget_exceeded,
                               "the auxiliary document \"" + m_spec + "\" nests a list or a mapping deeper than " + std::to_string(container_depth_bound)
                                       + " levels; this load cannot continue");
        m_ctx.reported = eval_failure_kind::exhausted;
        throw refusal;
    }

    void nest(std::uintptr_t container, std::uintptr_t node)
    {
        const std::size_t inner = m_held[node] + 1;
        m_held[container]       = std::max(m_held[container], inner);
    }

private:
    yaml_context &m_ctx;
    std::string m_spec;
    std::unordered_map<std::uintptr_t, std::size_t> m_held;
};

}

#endif
