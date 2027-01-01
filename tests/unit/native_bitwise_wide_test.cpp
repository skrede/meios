#include "list_probe.h"

#include "meios/xacro/big_integer.h"

#include <meios/xacro.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <optional>

using lists::check_renders;
using meios::detail::big_integer;

namespace
{

// The values one below, at and one above each width where a limb or the 64-bit range ends, in both signs.
std::vector<big_integer> edges()
{
    const big_integer one{std::int64_t{1}};
    std::vector<big_integer> pool{big_integer{std::int64_t{0}}, one, -one};
    for(const std::size_t width : {std::size_t{31}, std::size_t{32}, std::size_t{63}, std::size_t{64}, std::size_t{96}})
        for(const big_integer &near : {(one << width) - one, one << width, (one << width) + one})
        {
            pool.push_back(near);
            pool.push_back(-near);
        }
    return pool;
}

std::string rendered(const std::string &expression)
{
    return lists::resolve(expression).text;
}

}

TEST_CASE("the operators compute past 64 bits over infinite two's complement", "[native][bitwise]")
{
    check_renders({{"1 << 63", "9223372036854775808"}, {"-1 << 63", "-9223372036854775808"}, {"-1 << 64", "-18446744073709551616"}, {"-(2 ** 70) - 1 >> 70", "-2"},
                   {"2 ** 70 >> 70", "1"}, {"2 ** 70 >> 71", "0"}, {"-(2 ** 70) >> 70", "-1"}, {"-(2 ** 70) >> 71", "-1"}, {"2 ** 70 >> 10 ** 30", "0"}, {"-(2 ** 70) >> 10 ** 30", "-1"}});
    check_renders({{"(-1 & 2 ** 70) == 2 ** 70", "True"}, {"-1 | 2 ** 70", "-1"}, {"-(2 ** 70) | 1", "-1180591620717411303423"}, {"-(2 ** 70) ^ 1", "-1180591620717411303423"},
                   {"~2 ** 70", "-1180591620717411303425"}, {"2 ** 64 ^ 2 ** 64", "0"}, {"~-(2 ** 64)", "18446744073709551615"}, {"~9223372036854775807", "-9223372036854775808"}});
}

TEST_CASE("sums and the bitwise operators agree over pairs of edge values", "[native][bitwise]")
{
    const std::vector<big_integer> pool = edges();
    for(const big_integer &a : pool)
        for(const big_integer &b : pool)
        {
            INFO("a = " << a.spelling() << ", b = " << b.spelling());
            const big_integer both = a & b, either = a | b, one_of = a ^ b;
            CHECK(a + b == one_of + both + both);
            CHECK(either == one_of + both);
            CHECK((a & b) == (b & a));
            const std::optional<std::int64_t> x = a.int64(), y = b.int64();
            if(!x || !y)
                continue;
            CHECK(both.int64() == (*x & *y));
            CHECK(either.int64() == (*x | *y));
            CHECK(one_of.int64() == (*x ^ *y));
        }
}

TEST_CASE("a complement is the negation less one over edge values", "[native][bitwise]")
{
    for(const big_integer &a : edges())
        CHECK(rendered("~(" + a.spelling() + ")") == (-a - big_integer{std::int64_t{1}}).spelling());
}
