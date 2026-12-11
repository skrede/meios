#include "eval_python_fixture.h"

#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <string>
#include <optional>
#include <string_view>

namespace
{

constexpr std::string_view loaded = "<xacro:property name=\"config\" value=\"${xacro.load_yaml('c.yaml')}\"/>";
constexpr std::string_view collections = "l: [1, 2]\nm: {a: 1}\n";

bool renders_after(std::string_view declared, std::string_view inner, std::string_view expected)
{
    INFO(declared << " then " << inner);
    const auto handle = std::make_shared<meios::evaluator_handle>(meios::python_evaluator{});
    const std::string document = std::string(header) + std::string(declared) + "<l>" + std::string(inner) + "</l></robot>";
    const outcome got = run(document, meios::eval_policy::fail, handle, std::string(collections));
    return leaves(got, "<l>" + std::string(expected) + "</l>");
}

bool renders(std::string_view inner, std::string_view expected)
{
    return renders_after("", inner, expected);
}

}

TEST_CASE("a function the built-in evaluator does not call renders under the python evaluator, bare or under a head", "[eval_python][python_only]")
{
    CHECK(renders("${log(e)}", "1.0"));
    CHECK(renders("${math.log(1)}", "0.0"));
    CHECK(renders("${pow(2, 3)}", "8.0"));
    CHECK(renders("${math.exp(0)}", "1.0"));
    CHECK(renders("${int(2.5)}", "2"));
    CHECK(renders("${float(2)}", "2.0"));
    CHECK(renders("${str(2)}", "2"));
    CHECK(renders("${bool(0)}", "False"));
    CHECK(renders("${len('ab')}", "2"));
    CHECK(renders("${round(2.5)}", "2"));
    CHECK(renders("${list('ab')[1]}", "b"));
    CHECK(renders("${list(map(float, (1, 2)))[0]}", "1.0"));
    CHECK(renders("${python.list(python.filter(bool, (0, 2)))[0]}", "2"));
    CHECK(renders("${python.sum((1, 2))}", "3"));
}

TEST_CASE("a backslash escape in either quote style renders under the python evaluator", "[eval_python][python_only]")
{
    CHECK(renders("${'a\\x41'}", "aA"));
    CHECK(renders("${\"a\\x41\"}", "aA"));
    CHECK(renders("${len('a\\tb')}", "3"));
}

TEST_CASE("a loaded sequence or mapping written into text renders under the python evaluator", "[eval_python][python_only]")
{
    CHECK(renders_after(loaded, "${config.l}", "[1, 2]"));
    CHECK(renders_after(loaded, "${config.m}", "{'a': 1}"));
}

TEST_CASE("a called mapping operation that returns a value renders under the python evaluator", "[eval_python][python_only]")
{
    CHECK(renders_after(loaded, "${config.get('l')}", "[1, 2]"));
    CHECK(renders_after(loaded, "${config.copy()}", "{'l': [1, 2], 'm': {'a': 1}}"));
}

TEST_CASE("an argument holding a mapping renders under the python evaluator", "[eval_python][python_only]")
{
    constexpr std::string_view declared = "<xacro:arg name=\"a\" default=\"${dict(k=1)}\"/>";
    CHECK(renders_after(declared, "$(arg a)", "{'k': 1}"));
    CHECK(renders_after(declared, "$(eval a)", "{'k': 1}"));
}

TEST_CASE("a sequence or mapping formatted under s renders under the python evaluator", "[eval_python][python_only]")
{
    CHECK(renders_after(loaded, "${'%s' % config.l}", "[1, 2]"));
    CHECK(renders("${'%s' % dict(a=1)}", "{'a': 1}"));
    CHECK(renders("${'%s' % 'a b'.split()}", "['a', 'b']"));
}

TEST_CASE("an identity test between values renders under the python evaluator", "[eval_python][python_only]")
{
    CHECK(renders("${1 is 1}", "True"));
    CHECK(renders("${'a' is not 'b'}", "True"));
}

TEST_CASE("a list, tuple or set literal renders under the python evaluator", "[eval_python][python_only]")
{
    CHECK(renders("${[1, 2]}", "[1, 2]"));
    CHECK(renders("${[1, 2][1]}", "2"));
    CHECK(renders("${(1, 2)[1]}", "2"));
    CHECK(renders("$(eval 3 in {1, 3})", "True"));
}

TEST_CASE("a comprehension, a generator expression and a lambda render under the python evaluator", "[eval_python][python_only]")
{
    CHECK(renders("${[x for x in 'ab'][1]}", "b"));
    CHECK(renders("${max(x for x in (1, 2))}", "2"));
    CHECK(renders("${(lambda: 3)()}", "3"));
}

TEST_CASE("a raw, triple-quoted or implicitly concatenated literal renders under the python evaluator", "[eval_python][python_only]")
{
    CHECK(renders("${r'a'}", "a"));
    CHECK(renders("${'''a'''}", "a"));
    CHECK(renders("${'a' 'b'}", "ab"));
}

TEST_CASE("the mapping constructor over pairs or beside keywords renders under the python evaluator", "[eval_python][python_only]")
{
    CHECK(renders("${dict([('a', 1)])['a']}", "1"));
    CHECK(renders("${dict([('a', 1)], b=2)['b']}", "2"));
}

TEST_CASE("r and a of a string write it in quotes under the python evaluator", "[eval_python][python_only]")
{
    CHECK(renders("${'%r' % 'x'}", "'x'"));
    CHECK(renders("${'%a' % 'x'}", "'x'"));
}

TEST_CASE("an imaginary literal renders under the python evaluator where its result has a text form", "[eval_python][python_only]")
{
    CHECK(renders("${1j.imag}", "1.0"));
    CHECK(renders("${str(7j)}", "7j"));
    CHECK(renders("${python.abs(3+4j)}", "5.0"));
}
