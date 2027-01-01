#include "stack_meter.h"
#include "ceiling_probe.h"
#include "headroom_probe.h"

#include "meios/xacro/eval_session.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <cstddef>
#include <optional>
#include <string_view>

using ceiling::load;
using ceiling::resolve;
using ceiling::deferred_chain;
using headroom::keeps_ninefold;
using headroom::skip_unless_metered;

namespace
{

constexpr std::size_t chain_levels = 164;

std::string opening(std::size_t depth)
{
    return std::string(depth, '[');
}

std::string closing(std::size_t depth)
{
    std::string text(depth, ']');
    for(std::size_t at = 0; at < depth; ++at)
        text += "[0]";
    return text;
}

std::string nested(std::size_t depth)
{
    return "${" + opening(depth) + "n" + closing(depth) + "}";
}

std::string repeated(std::string_view one, std::size_t times)
{
    std::string text;
    for(std::size_t at = 0; at < times; ++at)
        text += one;
    return text;
}

std::size_t deepest(std::string (&shape)(std::size_t), std::size_t cap)
{
    std::size_t depth = 0;
    while(depth < cap && resolve(shape(depth + 1)).survived)
        ++depth;
    return depth;
}

// The deepest the ceiling admits is counted and not only metered, so a level that comes to cost less shows here.
void check_nested(std::string_view open, std::string_view inner, std::string_view close, std::size_t expected)
{
    const auto shape = [=](std::size_t depth) { return "${" + repeated(open, depth) + std::string(inner) + repeated(close, depth) + "}"; };
    std::size_t most = 0;
    while(most < 40 && resolve(shape(most + 1)).survived)
        ++most;
    CHECK(most == expected);
    skip_unless_metered();
    CHECK(keeps_ninefold([&] { return resolve(shape(0)).survived; }, [&] { return resolve(shape(most)).survived; }));
}

void check_deferred(std::string_view open, std::string_view close, std::size_t expected)
{
    std::size_t most = 0;
    while(most < 40 && load(deferred_chain(1, repeated(open, most + 1), repeated(close, most + 1))).rendered)
        ++most;
    CHECK(most == expected);
    CHECK(load(deferred_chain(chain_levels, repeated(open, most), repeated(close, most))).rendered);
    skip_unless_metered();
    CHECK(keeps_ninefold(repeated(open, most), repeated(close, most), chain_levels));
}

}

TEST_CASE("nested list literals keep ninefold headroom at the deepest the ceiling admits", "[native][depth][headroom]")
{
    const std::size_t most = deepest(nested, 15);
    CHECK(most == 13);
    skip_unless_metered();
    CHECK(keeps_ninefold([] { return resolve(nested(0)).survived; }, [most] { return resolve(nested(most)).survived; }));
}

TEST_CASE("deferred reads inside one list element keep ninefold headroom at 164 levels", "[native][depth][headroom]")
{
    CHECK(load(deferred_chain(chain_levels, opening(1), closing(1))).rendered);
    skip_unless_metered();
    CHECK(keeps_ninefold(opening(1), closing(1), chain_levels));
}

// One bracket level more leaves no room for the level a read starts, as fourteen parentheses do.
TEST_CASE("deferred reads inside twelve list levels keep ninefold headroom at 164 levels", "[native][depth][headroom]")
{
    CHECK(load(deferred_chain(chain_levels, opening(12), closing(12))).rendered);
    CHECK(ceiling::refused_on_depth(load(deferred_chain(1, opening(13), closing(13)))));
    skip_unless_metered();
    CHECK(keeps_ninefold(opening(12), closing(12), chain_levels));
}

TEST_CASE("nested slice bounds keep ninefold headroom at the deepest the ceiling admits", "[native][depth][headroom]")
{
    check_nested("[1, 1][", "1", ":][0]", 12);
}

TEST_CASE("parentheses nested as right operands of the weakest operator keep ninefold headroom at the deepest the ceiling admits", "[native][depth][headroom]")
{
    check_nested("1 | (", "1", ")", 13);
}

TEST_CASE("deferred reads inside nested slice bounds keep ninefold headroom at 164 levels", "[native][depth][headroom]")
{
    check_deferred("[1, 1][", ":][0]", 11);
}

TEST_CASE("nested len and str calls keep ninefold headroom at the deepest the ceiling admits", "[native][depth][headroom]")
{
    check_nested("str(len(", "n", "))", 5);
}

TEST_CASE("deferred reads inside nested str calls keep ninefold headroom at 164 levels", "[native][depth][headroom]")
{
    check_deferred("str(", ")", 9);
}

TEST_CASE("nested replace calls keep ninefold headroom at the deepest the ceiling admits", "[native][depth][headroom]")
{
    check_nested("'a'.replace('a', ", "n", ")", 10);
}

TEST_CASE("deferred reads inside nested replace calls keep ninefold headroom at 164 levels", "[native][depth][headroom]")
{
    check_deferred("'a'.replace('a', str(", "))", 4);
}

TEST_CASE("nested mappings read by their keys keep ninefold headroom at the deepest the ceiling admits", "[native][depth][headroom]")
{
    check_nested("list(dict(a=", "n", ").keys())", 5);
}

TEST_CASE("comprehensions nested in their elements keep ninefold headroom at the deepest the ceiling admits", "[native][depth][headroom]")
{
    check_nested("[", "n", " for x in [1]]", 10);
}

TEST_CASE("comprehensions nested in their iterables keep ninefold headroom at the deepest the ceiling admits", "[native][depth][headroom]")
{
    check_nested("[x for x in ", "n", "]", 11);
}

TEST_CASE("comprehensions nested in their conditions keep ninefold headroom at the deepest the ceiling admits", "[native][depth][headroom]")
{
    check_nested("[1 for x in [1] if ", "n", "]", 10);
}

TEST_CASE("deferred reads inside nested elements keep ninefold headroom at 164 levels", "[native][depth][headroom]")
{
    check_deferred("[", " for x in [1]][0]", 9);
}

TEST_CASE("deferred reads inside nested iterables keep ninefold headroom at 164 levels", "[native][depth][headroom]")
{
    check_deferred("[x for x in ", " and 'a']", 10);
}

TEST_CASE("deferred reads inside nested conditions keep ninefold headroom at 164 levels", "[native][depth][headroom]")
{
    check_deferred("[1 for x in [1] if ", "]", 9);
}

TEST_CASE("a container at the deepest level admitted is built, compared, written and destroyed on a 512 KiB thread", "[native][depth][headroom]")
{
    const std::size_t most  = meios::detail::container_depth_bound;
    const std::string last  = "p" + std::to_string(most);
    const std::string asked = "p" + std::to_string(most - 1) + " in " + last + "}${" + last;
    const std::string deep  = ceiling::wrapped_properties(most, "[", "]", asked);

    CHECK(load(deep).rendered);
    skip_unless_metered();
    bool rendered = false;
    const std::optional<std::size_t> used = stack_meter::stack_used(headroom::thread_stack, [&] { rendered = load(deep).rendered; });
    REQUIRE(used);
    UNSCOPED_INFO("stack used at " << most << " levels " << *used << " bytes");
    CHECK(rendered);
    CHECK(*used < headroom::thread_stack);
}
