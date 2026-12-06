#include "eval_python_scope_fixture.h"

#include <catch2/catch_test_macros.hpp>

#include <string>

using scope_probe::link;
using scope_probe::load;
using scope_probe::property;

TEST_CASE("a single-quoted brace inside a comment closes the span and the rest renders as text", "[eval_python][render]")
{
    REQUIRE(scope_probe::renders(load(link("${1 #'}'}")), "1'}"));
}

TEST_CASE("a double-quoted brace inside a comment closes the span and the rest renders as text", "[eval_python][render]")
{
    REQUIRE(scope_probe::renders(load(link("${1 #&quot;}&quot;}")), "1&quot;}"));
}

TEST_CASE("a property read before a comment renders, and the text after the comment's brace follows it", "[eval_python][render]")
{
    REQUIRE(scope_probe::renders(load(property("x", "v") + link("${x #'}x'}")), "vx'}"));
}

TEST_CASE("a quote a comment opens leaves the span closed at the comment's brace", "[eval_python][render]")
{
    REQUIRE(scope_probe::renders(load(link("${1 #'}")), "1"));
}

TEST_CASE("a newline ends a comment and the expression runs on to the span's own brace", "[eval_python][render]")
{
    REQUIRE(scope_probe::renders(load(link("${(1 #'&#10;+ 2)}")), "3"));
}

TEST_CASE("a brace inside a string literal stays in the literal", "[eval_python][render]")
{
    REQUIRE(scope_probe::renders(load(link("${'a}b'}")), "a}b"));
}

TEST_CASE("a single-quoted macro default holding a span binds the span's text", "[eval_python][render]")
{
    const std::string macro = "<xacro:macro name=\"m\" params=\"p:='${x}'\">" + link("[${p}|${p*2}]") + "</xacro:macro>";
    REQUIRE(scope_probe::renders(load(property("x", "1") + macro + "<xacro:m/>"), "[1|11]"));
}

TEST_CASE("a single-quoted numeric default binds text, so a product repeats it", "[eval_python][render]")
{
    const std::string macro = "<xacro:macro name=\"m\" params=\"p:='1'\">" + link("[${p}|${p*2}]") + "</xacro:macro>";
    REQUIRE(scope_probe::renders(load(macro + "<xacro:m/>"), "[1|11]"));
}
