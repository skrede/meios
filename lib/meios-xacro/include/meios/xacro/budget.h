#ifndef HPP_GUARD_MEIOS_XACRO_BUDGET_H
#define HPP_GUARD_MEIOS_XACRO_BUDGET_H

#include <cstddef>

namespace meios
{

// A walk level costs about a kilobyte of native stack (998 bytes under gcc 16.2 at -O0, 1 004 under clang 22.1 at -O2),
// so 128 levels fit a 512 KiB thread beside the expression-depth ceiling's share; the deepest description seen is 11.
inline constexpr std::size_t default_expansion_depth_ceiling = 128;

// Depth alone misses a shallow, wide macro fan-out and the volume counts alone miss a deep recursion, so the three are
// tracked separately; any one crossing its ceiling halts expansion with a resource diagnostic.
struct expansion_limits
{
    expansion_limits(std::size_t work_ceiling = 1'000'000,
                     std::size_t node_ceiling = 100'000,
                     std::size_t depth_ceiling = default_expansion_depth_ceiling)
        : work(work_ceiling), output_nodes(node_ceiling), depth(depth_ceiling)
    {
    }

    std::size_t work;
    std::size_t output_nodes;
    std::size_t depth;
};

// Depth is the high-water mark of the live recursion, not a running total.
struct expansion_counters
{
    expansion_counters() : work(0), output_nodes(0), depth(0) {}

    std::size_t work;
    std::size_t output_nodes;
    std::size_t depth;
};

}

#endif
