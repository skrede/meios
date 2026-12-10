#include "ceiling_probe.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <cstddef>

namespace
{

meios::evaluator_limits collection(std::size_t elements)
{
    return meios::evaluator_limits{ 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, elements };
}

ceiling::outcome once(std::string_view expression, const meios::evaluator_limits &ceilings)
{
    meios::detail::eval_session session(ceilings);
    return ceiling::evaluate(expression, session);
}

std::string separator_only(std::size_t separators)
{
    return "'" + std::string(separators, ',') + "'.split(',')";
}

}

// A separator-only literal is one token whose value is read off its own leaf, and every field it yields is empty, so
// neither the byte nor the string-length axis moves and the element bound alone answers.
TEST_CASE("a separator-heavy split refuses at the element bound, not after the input",
          "[native][elements]")
{
    constexpr std::size_t bound = 100;
    constexpr std::size_t separators = 1'000'000;

    const meios::evaluator_limits ceilings = collection(bound);
    meios::detail::eval_session session(ceilings);
    const ceiling::outcome refused = ceiling::evaluate(separator_only(separators), session);

    CHECK(separators + 1 > 1000 * bound);
    CHECK(refused.refused_on("collection element"));
    CHECK(session.counters.elements == bound);
}

TEST_CASE("the element bound admits a split of exactly its worth and refuses one field more",
          "[native][elements]")
{
    CHECK(once("'a,b,c'.split(',')[2]", collection(3)).rendered == "c");
    CHECK(once("'a,b,c'.split(',')[2]", collection(2)).refused_on("collection element"));
    CHECK(once("'a,b'.split(',')[0]", collection(2)).rendered == "a");
    CHECK(once("'a,b'.split(',')[0]", collection(1)).refused_on("collection element"));
}

// The mapping constructor is the grammar's other collection producer, and it charges through a
// different function, so a bound holding on the split says nothing about it.
TEST_CASE("the mapping constructor charges one element for each keyword entry it takes",
          "[native][elements]")
{
    CHECK(once("dict(a=1, b=2, c=3)['c']", collection(3)).rendered == "3");
    CHECK(once("dict(a=1, b=2, c=3)['c']", collection(2)).refused_on("collection element"));
    CHECK(once("dict(a=1)['a']", collection(1)).rendered == "1");
    CHECK_FALSE(once("dict()", collection(1)).failed);
}

TEST_CASE("the element budget accumulates across the expressions of one load",
          "[native][elements]")
{
    const meios::evaluator_limits ceilings = collection(4);
    meios::detail::eval_session session(ceilings);

    CHECK(ceiling::evaluate("'a,b'.split(',')[0]", session).rendered == "a");
    CHECK(session.counters.elements == 2);
    CHECK(ceiling::evaluate("dict(a=1, b=2)['b']", session).rendered == "2");
    CHECK(session.counters.elements == 4);
    CHECK(ceiling::evaluate("'a,b'.split(',')[0]", session).refused_on("collection element"));
}

// A dropped empty field is never built, so only the fields tokenize keeps are charged.
TEST_CASE("tokenize charges one element for each field it keeps", "[native][elements]")
{
    CHECK(once("xacro.tokenize('a,b,c')[2]", collection(3)).rendered == "c");
    CHECK(once("xacro.tokenize('a,b,c')[2]", collection(2)).refused_on("collection element"));
    CHECK(once("xacro.tokenize('a,,,,b')[1]", collection(2)).rendered == "b");
    CHECK(once("xacro.tokenize('a,,b', skip_empty=False)[2]", collection(2)).refused_on("collection element"));
}
