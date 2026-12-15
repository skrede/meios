#include "ceiling_probe.h"
#include "headroom_probe.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <cstddef>
#include <string_view>

using ceiling::load;
using ceiling::resolve;
using ceiling::admitted;
using ceiling::deferred_chain;
using ceiling::refused_on_depth;
using headroom::chain;
using headroom::metered;
using headroom::keeps_ninefold;
using headroom::skip_unless_metered;

namespace
{

// A chain past this depth is resolved on demand rather than nested, so its stack stays that of a short one.
constexpr std::size_t chain_levels = 164;
constexpr std::size_t chain_allowance = 4 * 1024;

std::string parenthesized(std::size_t depth)
{
    return "${" + std::string(depth, '(') + "n" + std::string(depth, ')') + "}";
}

std::size_t deepest_parentheses(std::size_t cap)
{
    std::size_t depth = 0;
    while(depth < cap && resolve(parenthesized(depth + 1)).survived)
        ++depth;
    return depth;
}

std::string opening(std::size_t depth)
{
    return std::string(depth, '(');
}

std::string closing(std::size_t depth)
{
    return " + 1" + std::string(depth, ')');
}

}

TEST_CASE("nested parentheses keep ninefold headroom at the deepest the ceiling admits", "[native][depth][headroom]")
{
    CHECK(deepest_parentheses(15) == 14);
    CHECK_FALSE(resolve(parenthesized(15)).survived);
    skip_unless_metered();
    CHECK(keeps_ninefold([] { return resolve(parenthesized(0)).survived; }, [] { return resolve(parenthesized(14)).survived; }));
}

TEST_CASE("nested expression spans keep ninefold headroom at the deepest the ceiling admits", "[native][depth][headroom]")
{
    const std::size_t most = admitted(meios::detail::nested_scan_cost);

    CHECK(most == 47);
    skip_unless_metered();
    CHECK(keeps_ninefold([] { return resolve(ceiling::nested_expressions(0)).survived; }, [most] { return resolve(ceiling::nested_expressions(most)).survived; }));
}

TEST_CASE("a chain of bare deferred reads keeps ninefold headroom at 164 levels", "[native][depth][headroom]")
{
    CHECK(load(deferred_chain(chain_levels, "", "")).rendered);
    skip_unless_metered();
    CHECK(keeps_ninefold("", "", chain_levels));
}

TEST_CASE("a chain of deferred reads inside arithmetic keeps ninefold headroom at 164 levels", "[native][depth][headroom]")
{
    CHECK(load(deferred_chain(chain_levels, "", closing(0))).rendered);
    skip_unless_metered();
    CHECK(keeps_ninefold("", closing(0), chain_levels));
}

TEST_CASE("deferred reads inside one parenthesis keep ninefold headroom at 164 levels", "[native][depth][headroom]")
{
    CHECK(load(deferred_chain(chain_levels, opening(1), closing(1))).rendered);
    skip_unless_metered();
    CHECK(keeps_ninefold(opening(1), closing(1), chain_levels));
}

TEST_CASE("deferred reads inside three parentheses keep ninefold headroom at 164 levels", "[native][depth][headroom]")
{
    CHECK(load(deferred_chain(chain_levels, opening(3), closing(3))).rendered);
    skip_unless_metered();
    CHECK(keeps_ninefold(opening(3), closing(3), chain_levels));
}

TEST_CASE("deferred reads inside five parentheses keep ninefold headroom at 164 levels", "[native][depth][headroom]")
{
    CHECK(load(deferred_chain(chain_levels, opening(5), closing(5))).rendered);
    skip_unless_metered();
    CHECK(keeps_ninefold(opening(5), closing(5), chain_levels));
}

TEST_CASE("deferred reads inside ten parentheses keep ninefold headroom at 164 levels", "[native][depth][headroom]")
{
    CHECK(load(deferred_chain(chain_levels, opening(10), closing(10))).rendered);
    skip_unless_metered();
    CHECK(keeps_ninefold(opening(10), closing(10), chain_levels));
}

TEST_CASE("deferred reads inside thirteen parentheses keep ninefold headroom at 164 levels", "[native][depth][headroom]")
{
    CHECK(load(deferred_chain(chain_levels, opening(13), closing(13))).rendered);
    skip_unless_metered();
    CHECK(keeps_ninefold(opening(13), closing(13), chain_levels));
}

TEST_CASE("a bare chain of 164 takes the stack of a chain of eight plus a fixed allowance", "[native][depth][headroom]")
{
    skip_unless_metered();
    bool rendered           = chain(8)();
    const std::size_t eight = metered(chain(8), rendered);
    const std::size_t half  = metered(chain(chain_levels / 2), rendered);
    const std::size_t deep  = metered(chain(chain_levels), rendered);
    CHECK(rendered);
    UNSCOPED_INFO("stack used by a chain of eight " << eight << " bytes, by a chain of " << chain_levels / 2 << " " << half << ", by a chain of " << chain_levels << " " << deep);
    CHECK(deep <= eight + chain_allowance);
}

// The reading parser's nesting and the levels beneath it share the one ceiling, so a read from
// inside this many parentheses has no room left for the level it would start.
TEST_CASE("a deferred read inside fourteen or more parentheses refuses at its first level", "[native][depth][headroom]")
{
    for(const std::size_t depth : {std::size_t{14}, std::size_t{15}, std::size_t{19}, std::size_t{100}})
    {
        INFO(depth << " parentheses");
        CHECK(refused_on_depth(load(deferred_chain(1, opening(depth), closing(depth)))));
    }
}
