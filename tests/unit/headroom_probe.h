#ifndef HPP_GUARD_MEIOS_UNIT_HEADROOM_PROBE_H
#define HPP_GUARD_MEIOS_UNIT_HEADROOM_PROBE_H

#include "stack_meter.h"
#include "ceiling_probe.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <cstddef>
#include <optional>
#include <functional>
#include <string_view>

namespace headroom
{

inline constexpr std::size_t thread_stack = 512 * 1024;

// Called after a case's counts and before its metered assertion: a skip raised inside an assertion
// is reported as an unexpected exception.
inline void skip_unless_metered()
{
    if(!stack_meter::headroom_measured)
        SKIP("the stack figures belong to an unoptimized, uninstrumented build with a stack meter");
}

inline std::size_t metered(const std::function<bool()> &run, bool &rendered)
{
    const std::optional<std::size_t> used = stack_meter::stack_used(thread_stack, [&] { rendered = run() && rendered; });
    REQUIRE(used);
    return *used;
}

inline std::function<bool()> chain(std::size_t levels, std::string_view open = "", std::string_view close = "")
{
    return [=] { return ceiling::load(ceiling::deferred_chain(levels, open, close)).rendered; };
}

// The empty run goes once unmetered first, since a first run initializes statics whose frames
// would otherwise count against the fixed cost alone.
inline bool keeps_ninefold(const std::function<bool()> &empty, const std::function<bool()> &longest)
{
    bool rendered            = empty();
    const std::size_t base   = metered(empty, rendered);
    const std::size_t loaded = metered(longest, rendered);
    CHECK(rendered);
    UNSCOPED_INFO("stack used with no level " << base << " bytes, with the admitted length " << loaded);
    return stack_meter::keeps_ninefold(base, loaded, thread_stack);
}

inline bool keeps_ninefold(std::string_view open, std::string_view close, std::size_t levels)
{
    bool rendered            = chain(0, open, close)();
    const std::size_t base   = metered(chain(0, open, close), rendered);
    const std::size_t half   = metered(chain(levels / 2, open, close), rendered);
    const std::size_t loaded = metered(chain(levels, open, close), rendered);
    CHECK(rendered);
    UNSCOPED_INFO("stack used with no level " << base << " bytes, at half the length " << half << ", with the admitted length " << loaded);
    return stack_meter::keeps_ninefold(base, loaded, thread_stack);
}

}

#endif
