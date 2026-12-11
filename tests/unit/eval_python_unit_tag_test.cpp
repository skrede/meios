#include "eval_python_fixture.h"

#include <meios/xacro/evaluator_handle.h>

#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <string>
#include <utility>
#include <string_view>

namespace
{

constexpr std::string_view declarations = "<xacro:arg name=\"x\" default=\"0.5\"/><xacro:property name=\"q\" value=\"1\"/>";

outcome loaded_tag(std::string_view tagged)
{
    const auto handle    = std::make_shared<meios::evaluator_handle>(meios::python_evaluator{});
    std::string document = span_document("${xacro.load_yaml('u.yaml')['a']}");
    document.insert(header.size(), declarations);
    return run(document, meios::eval_policy::fail, handle, "a: " + std::string(tagged) + "\n");
}

bool loads(std::string_view tagged, std::string_view value)
{
    INFO(tagged);
    return leaves(loaded_tag(tagged), "<l>" + std::string(value) + "</l>");
}

bool refuses_once(std::string_view tagged, std::string_view naming)
{
    INFO(tagged);
    const outcome got = loaded_tag(tagged);
    return !got.expanded.has_value() && got.errors == 1 && got.reported.find(naming) != std::string::npos;
}

}

TEST_CASE("a unit-tagged scalar is evaluated as an expression over the global names under the python evaluator", "[eval_python][yaml][unit_tag]")
{
    CHECK(loads("!radians pi/2", "1.5707963267948966"));
    CHECK(loads("!degrees 0x10", "0.2792526803190927"));
    CHECK(loads("!radians radians(90)", "1.5707963267948966"));
    CHECK(loads("!radians 1_0", "10.0"));
    CHECK(loads("!radians math.sqrt(4)", "2.0"));
}

TEST_CASE("a unit-tagged text converts as float() converts its value under the python evaluator", "[eval_python][yaml][unit_tag]")
{
    CHECK(loads("!meters ' 2 '", "2.0"));
    CHECK(loads("!radians \"'1'\"", "1.0"));
    CHECK(loads("!radians xacro.arg('x')", "0.5"));
    CHECK(loads("!degrees 180", "3.141592653589793"));
    CHECK(loads("!radians 1.5", "1.5"));
}

TEST_CASE("a unit-tagged scalar reads no property and loads no further document under the python evaluator", "[eval_python][yaml][unit_tag]")
{
    CHECK(refuses_once("!radians q", "'q'"));
    CHECK(refuses_once("!radians ''", "does not evaluate to a number"));
    CHECK(refuses_once("!radians xacro.load_yaml('u.yaml')", "load_yaml"));
    CHECK(refuses_once("!radians xacro.arg('nope')", "'nope'"));
    CHECK(refuses_once("!radians \"[1]\"", "does not evaluate to a number"));
}

TEST_CASE("a unit-tagged text the guard refuses is never evaluated under the python evaluator", "[eval_python][yaml][unit_tag]")
{
    CHECK(refuses_once("!radians __import__('os')", "dunder-identifier: __import__"));
    CHECK(refuses_once("!radians vars(1)", "non-allowlisted-builtin: vars"));
    CHECK(refuses_once("!radians ' ().__class__'", "dunder-identifier: __class__"));
    CHECK(refuses_once("!radians python.len.__self__", "dunder-identifier: __self__"));
}

TEST_CASE("an aliased or recursive document resolves each tagged scalar once under the python evaluator", "[eval_python][yaml][unit_tag]")
{
    CHECK(loads("[&t !radians 2, *t, *t]\nb: &r [*r]", "[2.0, 2.0, 2.0]"));
}

TEST_CASE("a unit-tagged scalar that evaluates to a non-finite real renders it under the python evaluator", "[eval_python][yaml][unit_tag]")
{
    CHECK(loads("!meters 1e400", "inf"));
    CHECK(loads("!radians inf", "inf"));
    CHECK(loads("!meters nan", "nan"));
    CHECK(loads("!meters -inf", "-inf"));
}
