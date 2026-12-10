#include "arith_probe.h"

#include "meios/xacro/lexer.h"

#include <meios/xacro.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <utility>
#include <functional>
#include <string_view>
#include <initializer_list>

namespace
{

using rendering = std::pair<std::string_view, std::string_view>;

std::string rendered(std::string_view expression, const meios::eval_scope &scope)
{
    arith::recorder heard;
    meios::log_sink_f sink{std::ref(heard)};
    meios::core_evaluator evaluator;
    const meios::value result = evaluator.eval(expression, scope, sink);
    REQUIRE_FALSE(evaluator.failed());
    return meios::render_scalar(result).value_or(std::string());
}

void require_renders(std::initializer_list<rendering> rows)
{
    for(const auto &[expression, text] : rows)
    {
        INFO("expression: " << expression);
        CHECK(rendered(expression, meios::eval_scope{}) == text);
    }
}

meios::eval_failure_kind refusal_kind(std::string_view expression)
{
    arith::recorder heard;
    meios::log_sink_f sink{std::ref(heard)};
    meios::core_evaluator evaluator;
    evaluator.eval(expression, meios::eval_scope{}, sink);
    REQUIRE(evaluator.failed());
    REQUIRE_FALSE(heard.messages.empty());
    return evaluator.failure_kind();
}

}

TEST_CASE("None and is lex as keywords rather than names", "[native][null]")
{
    using kind = meios::detail::token_kind;
    std::vector<kind> kinds;
    for(const meios::detail::token &one : meios::detail::tokenize("x is None"))
        kinds.push_back(one.kind);
    CHECK(kinds == std::vector<kind>{kind::name, kind::kw_is, kind::kw_none, kind::end});
}

TEST_CASE("None reads as the null value and renders as None", "[native][null]")
{
    require_renders({{"None", "None"}, {"(None)", "None"}, {"not None", "True"}, {"1 if None else 2", "2"}});
}

TEST_CASE("equality with None holds only between two nulls", "[native][null]")
{
    require_renders({{"None == None", "True"}, {"1 == None", "False"}, {"None != 0", "True"}, {"None == 'None'", "False"}, {"'' != None", "True"}});
}

TEST_CASE("an ordering against None refuses as an ordering against any non-number does", "[native][null]")
{
    for(const std::string_view expression : {"None < 1", "1 >= None", "None <= None"})
    {
        INFO("expression: " << expression);
        CHECK(refusal_kind(expression) == refusal_kind("dict(a=1) < 1"));
    }
}

TEST_CASE("is None and is not None test for the null value", "[native][null]")
{
    require_renders({{"None is None", "True"}, {"1 is not None", "True"}, {"None is not None", "False"}, {"'a' is None", "False"}, {"0 is None", "False"}});
}

TEST_CASE("an identity test against anything but None is left to the python evaluator", "[native][null]")
{
    for(const std::string_view expression : {"1 is 1", "None is 1", "1 is not 1", "'a' is 'a'"})
    {
        INFO("expression: " << expression);
        const arith::outcome ran = arith::evaluate(expression);
        REQUIRE(ran.failed);
        CHECK(refusal_kind(expression) == meios::eval_failure_kind::unsupported);
        CHECK(ran.messages.front().find("use eval-python") != std::string::npos);
    }
}

TEST_CASE("not in is the negation of in", "[native][null]")
{
    require_renders({{"'a' not in 'abc'", "False"}, {"'z' not in 'abc'", "True"}, {"'a' not in dict(a=1)", "False"}, {"'b' not in dict(a=1)", "True"}, {"not 'a' not in 'abc'", "True"}});
}

TEST_CASE("not in refuses what in refuses, in the same words", "[native][null]")
{
    for(const auto &[negated, plain] : {rendering{"1 not in 'abc'", "1 in 'abc'"}, rendering{"'a' not in 1", "'a' in 1"}})
    {
        INFO("expression: " << negated);
        const arith::outcome got = arith::evaluate(negated);
        const arith::outcome want = arith::evaluate(plain);
        REQUIRE(got.failed);
        REQUIRE(want.failed);
        CHECK(got.messages == want.messages);
        CHECK(refusal_kind(negated) == refusal_kind(plain));
    }
}

TEST_CASE("a property bound to the null value compares equal to None", "[native][null]")
{
    meios::eval_scope scope;
    scope.set("a", meios::value{});
    CHECK(rendered("a == None", scope) == "True");
    CHECK(rendered("a != None", scope) == "False");
    CHECK(rendered("a is None", scope) == "True");
    CHECK(rendered("a is not None", scope) == "False");
}

TEST_CASE("a chain mixing equality and identity reads each link with its neighbor", "[native][null]")
{
    require_renders({{"None == None is None", "True"}, {"1 < 2 is None", "False"}, {"None is None == None", "True"}});
}
