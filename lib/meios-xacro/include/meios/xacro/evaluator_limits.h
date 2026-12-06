#ifndef HPP_GUARD_MEIOS_XACRO_EVALUATOR_LIMITS_H
#define HPP_GUARD_MEIOS_XACRO_EVALUATOR_LIMITS_H

#include "meios/xacro/evaluator_constructs.h"

#include <cstddef>

namespace meios
{

// Each ceiling bounds a different way author-supplied input grows. A ceiling given as zero takes its default, so no
// spelling means unbounded.
inline constexpr std::size_t default_yaml_node_ceiling = 100'000;
inline constexpr std::size_t default_yaml_depth_ceiling = 64;
inline constexpr std::size_t default_byte_ceiling = 8'000'000;
inline constexpr std::size_t default_token_ceiling = 1'000'000;
inline constexpr std::size_t default_step_ceiling = 10'000'000;
// One grammar entry is one stack frame and a parenthesis pair costs twelve, so this admits fourteen bracket levels and
// leaves every nested shape ninefold stack headroom on a 512 KiB thread in unoptimized gcc and clang builds.
inline constexpr std::size_t default_expression_depth_ceiling = 188;
// Charges denoted nodes, since nested anchors multiply what an alias denotes: at a fan-out of nine, five levels
// (672 588) pass and six (6 053 427) are refused. The auxiliary-node ceiling charges events and is blind to this.
inline constexpr std::size_t default_alias_expansion_ceiling = 1'000'000;
// Bounds a real base or exponent before the work; an integer power is bounded instead by the 4300 digits of its result.
// Past it is a refusal where xacro would answer, so it sits far above the largest recorded magnitude, 99 999 999 999.
inline constexpr std::size_t default_numeric_magnitude_ceiling = 1'000'000'000'000;
// Bounds the token span index, the one per-expression allocation, since the evaluator builds no tree. It is independent
// of the cumulative token ceiling: many short expressions cross that one, one wide expression crosses this one.
inline constexpr std::size_t default_expression_token_ceiling = 10'000;
// Any single produced string, in bytes rather than code points; the byte ceiling sums the same productions over a load.
inline constexpr std::size_t default_string_length_ceiling = 1'000'000;
// The elements of a produced collection: a field between adjacent separators costs nothing on the byte axes yet still
// occupies an element.
inline constexpr std::size_t default_element_ceiling = 100'000;

struct evaluator_limits
{
    evaluator_limits(std::size_t yaml_node_ceiling = default_yaml_node_ceiling,
                     std::size_t yaml_depth_ceiling = default_yaml_depth_ceiling,
                     std::size_t byte_ceiling = default_byte_ceiling,
                     std::size_t token_ceiling = default_token_ceiling,
                     std::size_t step_ceiling = default_step_ceiling,
                     std::size_t expression_depth_ceiling = default_expression_depth_ceiling,
                     std::size_t alias_expansion_ceiling = default_alias_expansion_ceiling,
                     std::size_t numeric_magnitude_ceiling = default_numeric_magnitude_ceiling,
                     std::size_t expression_token_ceiling = default_expression_token_ceiling,
                     std::size_t string_length_ceiling = default_string_length_ceiling,
                     std::size_t element_ceiling = default_element_ceiling)
        : yaml_nodes(finite(yaml_node_ceiling, default_yaml_node_ceiling)),
          yaml_depth(finite(yaml_depth_ceiling, default_yaml_depth_ceiling)),
          bytes(finite(byte_ceiling, default_byte_ceiling)),
          tokens(finite(token_ceiling, default_token_ceiling)),
          steps(finite(step_ceiling, default_step_ceiling)),
          expression_depth(finite(expression_depth_ceiling, default_expression_depth_ceiling)),
          alias_expansion(finite(alias_expansion_ceiling, default_alias_expansion_ceiling)),
          numeric_magnitude(finite(numeric_magnitude_ceiling, default_numeric_magnitude_ceiling)),
          expression_tokens(finite(expression_token_ceiling, default_expression_token_ceiling)),
          string_length(finite(string_length_ceiling, default_string_length_ceiling)),
          elements(finite(element_ceiling, default_element_ceiling))
    {
    }

    std::size_t yaml_nodes;
    std::size_t yaml_depth;
    std::size_t bytes;
    std::size_t tokens;
    std::size_t steps;
    std::size_t expression_depth;
    std::size_t alias_expansion;
    std::size_t numeric_magnitude;
    std::size_t expression_tokens;
    std::size_t string_length;
    std::size_t elements;

private:
    static std::size_t finite(std::size_t requested, std::size_t fallback)
    {
        return requested == 0 ? fallback : requested;
    }
};

// The construct set is per load like the counters, but nothing is charged against it and no ceiling bounds it.
struct evaluator_counters
{
    evaluator_counters()
        : yaml_nodes(0), yaml_depth(0), bytes(0), tokens(0), steps(0), expression_depth(0),
          alias_expansion(0), numeric_magnitude(0), expression_tokens(0), string_length(0),
          elements(0), constructs()
    {
    }

    std::size_t yaml_nodes;
    std::size_t yaml_depth;
    std::size_t bytes;
    std::size_t tokens;
    std::size_t steps;
    std::size_t expression_depth;
    std::size_t alias_expansion;
    std::size_t numeric_magnitude;
    std::size_t expression_tokens;
    std::size_t string_length;
    std::size_t elements;
    construct_set constructs;
};

}

#endif
