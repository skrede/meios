#include "value_builder.h"
#include "scalar_resolver.h"

#include "meios/xacro/value.h"

#include "meios/xacro/detail/value_node.h"

#include "meios/diagnostic/level.h"
#include "meios/diagnostic/diagnostic_code.h"

#include <yaml-cpp/mark.h>

#include <string>
#include <cstddef>
#include <utility>
#include <optional>
#include <string_view>

namespace meios::detail
{
namespace
{

// The seam receives bytes and never learns their path, so a position inside the auxiliary document
// cannot travel as a source_location.
std::string at_mark(const YAML::Mark &mark)
{
    return " at line " + std::to_string(mark.line + 1) + ", column "
         + std::to_string(mark.column + 1);
}

}

bool value_builder::expecting_key() const
{
    return !m_frames.empty() && !m_frames.back().listing && !m_frames.back().merging
        && !m_frames.back().key.has_value();
}

void value_builder::exercised(evaluator_construct one)
{
    m_counters.constructs.mark(one);
}

void value_builder::charge_node()
{
    if(m_counters.yaml_nodes >= m_limits.yaml_nodes)
        throw exhausted("auxiliary node");
    ++m_counters.yaml_nodes;
}

// Charges the nodes the alias denotes, not its one event: the node ceiling already charges events,
// and aliases denoting hundreds of millions of nodes take only a few dozen of them.
void value_builder::charge_alias(std::size_t denoted)
{
    if(denoted > m_limits.alias_expansion - m_counters.alias_expansion)
        throw exhausted("alias expansion");
    m_counters.alias_expansion += denoted;
}

// A node's anchor enters the table only once the node is finished: an anchor absent from the table
// is how an alias to an unfinished node is recognized.
void value_builder::remember(YAML::anchor_t anchor, const value &held, std::size_t denoted)
{
    if(anchor != YAML::NullAnchor)
        m_anchors.push_back(std::pair{ anchor, anchored{ held, denoted } });
}

// Null means an alias to an unfinished node; an alias to an undefined anchor never reaches here.
const value_builder::anchored *value_builder::anchor_at(YAML::anchor_t anchor) const
{
    for(const std::pair<YAML::anchor_t, anchored> &one : m_anchors)
    {
        if(one.first == anchor)
            return &one.second;
    }
    return nullptr;
}

void value_builder::admit_depth(std::size_t depth)
{
    if(depth > m_limits.yaml_depth)
        throw exhausted("auxiliary depth");
    if(depth > m_counters.yaml_depth)
        m_counters.yaml_depth = depth;
}

// Every value this builder produces passes through here, so a child later extracted from a mapping
// or a sequence carries the YAML origin by construction. Each part was admitted here before the value
// around it was built, so a refused value is one level past the bound and still safe to destroy.
void value_builder::deliver(value produced, std::size_t denoted, YAML::anchor_t anchor,
                            const YAML::Mark &mark)
{
    refuse_held();
    if(produced.depth() > container_depth_bound)
        throw exhausted("container depth");
    value marked = produced.with_yaml_origin();
    remember(anchor, marked, denoted);
    if(m_frames.empty())
    {
        if(m_root)
            throw stopped("more than one root", mark, yaml_failure::refused);
        m_root = std::move(marked);
        return;
    }
    m_frames.back().denoted += denoted;
    if(m_frames.back().merging)
        return merge_into(m_frames.back(), marked, mark);
    place(m_frames.back(), std::move(marked));
}

void value_builder::place(frame &top, value produced)
{
    if(top.listing)
    {
        top.items.push_back(std::move(produced));
        return;
    }
    top.entries.emplace_back(std::move(*top.key), std::move(produced));
    top.key.reset();
}

value value_builder::resolved(const std::string &text, const std::string &tag,
                              const YAML::Mark &mark)
{
    const scalar_result made = resolve_scalar(text, tag, m_operands);
    if(!made.resolved && made.refusal.empty())
        throw parse_stopped{ made.failure };
    if(!made.resolved)
        throw stopped(made.refusal, mark, made.failure);
    // A scalar without a tag carries one of the two non-specific tags and a text tag converts nothing, so any other
    // tag here is a unit tag the closed table converted.
    if(tag != "?" && tag != "!" && tag != str_tag)
        exercised(evaluator_construct::unit_tag);
    return *made.resolved;
}

parse_stopped value_builder::stopped(const std::string &construct, const YAML::Mark &mark,
                                     yaml_failure why)
{
    const diagnostic_code code = why == yaml_failure::unsupported
                                     ? diagnostic_code::unsupported_expression
                                     : diagnostic_code::expression_error;
    m_log.log(level::error, code, m_at,
              "the auxiliary document holds " + construct + at_mark(mark));
    return parse_stopped{ why };
}

parse_stopped value_builder::exhausted(std::string_view axis)
{
    m_log.log(level::error, diagnostic_code::expansion_budget_exceeded, m_at,
              "the evaluator's " + std::string(axis)
                  + " ceiling was reached; this load cannot continue");
    return parse_stopped{ yaml_failure::exhausted };
}

}
