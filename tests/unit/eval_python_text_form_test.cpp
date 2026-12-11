#include "eval_python_scope_fixture.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <string_view>

namespace
{

bool has_no_text_form(std::string_view expression, std::string_view what)
{
    INFO(expression);
    const include_tree::tree held;
    held.write("w.xacro", include_tree::robot(scope_probe::property("q", "7")));
    const std::string body = scope_probe::include_as("w.xacro", "n") + scope_probe::link("l${" + std::string(expression) + "}");
    const scope_probe::loaded got = scope_probe::load_with(held, body, scope_probe::python());
    return scope_probe::refuses_once(got, "has no text form") && scope_probe::refuses(got, what);
}

}

TEST_CASE("a global namespace written as text has no text form under the python evaluator", "[eval_python][text_form]")
{
    CHECK(has_no_text_form("math", "'math' names a namespace"));
    CHECK(has_no_text_form("python", "'python' names a namespace"));
    CHECK(has_no_text_form("xacro", "'xacro' names a namespace"));
}

TEST_CASE("an include namespace written as text has no text form under the python evaluator", "[eval_python][text_form]")
{
    CHECK(has_no_text_form("n", "'n' names a namespace"));
}

TEST_CASE("a builtin named without a call has no text form under the python evaluator", "[eval_python][text_form]")
{
    CHECK(has_no_text_form("len", "'len' names a function"));
    CHECK(has_no_text_form("math.sin", "'math.sin' names a function"));
}

TEST_CASE("a type named without a call has no text form under the python evaluator", "[eval_python][text_form]")
{
    CHECK(has_no_text_form("int", "'int' names a function"));
}

TEST_CASE("a xacro helper named without a call has no text form under the python evaluator", "[eval_python][text_form]")
{
    CHECK(has_no_text_form("xacro.arg", "'xacro.arg' names a function"));
}

TEST_CASE("a lambda has no text form under the python evaluator", "[eval_python][text_form]")
{
    CHECK(has_no_text_form("lambda: 1", "names a function"));
}

TEST_CASE("an operation bound to a value has no text form under the python evaluator", "[eval_python][text_form]")
{
    CHECK(has_no_text_form("(1).bit_length", "'(1).bit_length' names a bound operation"));
    CHECK(has_no_text_form("'a'.upper", "names a bound operation"));
    CHECK(has_no_text_form("[1].append", "'[1].append' names a bound operation"));
}

TEST_CASE("a bytes value has no text form under the python evaluator", "[eval_python][text_form]")
{
    CHECK(has_no_text_form("b'a'", "a bytes value has no text form"));
}

TEST_CASE("a refusal for a value with no text form writes no memory address", "[eval_python][text_form]")
{
    const include_tree::tree held;
    const scope_probe::loaded got = scope_probe::load_with(held, scope_probe::link("l${len}"), scope_probe::python());
    REQUIRE_FALSE(got.out.has_value());
    CHECK(got.out.error().message.find("0x") == std::string::npos);
}
