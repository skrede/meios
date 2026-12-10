#include "eval_python_scope_fixture.h"

#include <catch2/catch_test_macros.hpp>

using scope_probe::link;
using scope_probe::load;

TEST_CASE("an escaped quote inside a single-quoted literal renders as the quote", "[eval_python][render]")
{
    REQUIRE(scope_probe::renders(load(link("l_${'it\\'s'}")), "l_it's"));
}

TEST_CASE("an escaped quote inside a double-quoted literal renders as the quote", "[eval_python][render]")
{
    REQUIRE(scope_probe::renders(load(link("l_${&quot;a\\&quot;b&quot;}")), "l_a&quot;b"));
}
