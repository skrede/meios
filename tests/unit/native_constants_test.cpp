#include "arith_probe.h"

#include <meios/xacro.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <cstdint>
#include <utility>
#include <functional>
#include <string_view>
#include <initializer_list>

namespace
{

using rendering = std::pair<std::string_view, std::string_view>;

struct refusal
{
    meios::eval_failure_kind kind;
    std::string message;
};

refusal refused(std::string_view expression, const meios::eval_scope &scope = {})
{
    arith::recorder heard;
    meios::log_sink_f sink{std::ref(heard)};
    meios::core_evaluator evaluator;
    evaluator.eval(expression, scope, sink);
    REQUIRE(evaluator.failed());
    REQUIRE_FALSE(heard.messages.empty());
    return refusal{evaluator.failure_kind(), heard.messages.front()};
}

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

void require_python_only(std::initializer_list<std::string_view> expressions)
{
    for(const std::string_view expression : expressions)
    {
        INFO("expression: " << expression);
        const refusal got = refused(expression);
        CHECK(got.kind == meios::eval_failure_kind::unsupported);
        CHECK(got.message.find("use eval-python") != std::string::npos);
    }
}

}

TEST_CASE("the mathematical constants read bare", "[native][constants]")
{
    require_renders({{"pi", "3.141592653589793"}, {"e", "2.718281828459045"}, {"tau", "6.283185307179586"}, {"inf", "inf"}, {"-inf", "-inf"}, {"nan", "nan"}});
}

TEST_CASE("arithmetic and comparison over the bare infinity and NaN follow the real rules", "[native][constants]")
{
    require_renders({{"1 / inf", "0.0"}, {"inf - inf", "nan"}, {"nan != nan", "True"}, {"10**400 < inf", "True"}});
}

TEST_CASE("the math namespace reads every constant", "[native][constants]")
{
    require_renders({{"math.pi", "3.141592653589793"}, {"math.e", "2.718281828459045"}, {"math.tau", "6.283185307179586"}, {"math.inf", "inf"}, {"math.nan", "nan"}});
}

TEST_CASE("the math namespace calls the functions the built-in evaluator binds", "[native][constants]")
{
    require_renders({{"math.sqrt(4)", "2.0"}, {"math.floor(2.5)", "2"}, {"math.cos(0)", "1.0"}, {"math.atan2(1, 1)", "0.7853981633974483"}});
}

TEST_CASE("the python namespace calls min, max, abs and dict", "[native][constants]")
{
    require_renders({{"python.min(2, 1)", "1"}, {"python.max(1, 2)", "2"}, {"python.abs(-3)", "3"}, {"python.dict(a=1)['a']", "1"}});
}

TEST_CASE("a name either namespace holds that the built-in evaluator does not call is left to the python evaluator", "[native][constants]")
{
    require_python_only({"math.log(e)", "math.hypot(3, 4)", "math.erf", "python.len('ab')", "python.set('a')", "python.sorted([2, 1])", "python.list"});
}

TEST_CASE("a name neither namespace holds refuses as undefined", "[native][constants]")
{
    for(const std::string_view expression : {"math.nope", "python.nope", "math.abs(-3)", "math.max(1, 2)", "python.pi"})
    {
        INFO("expression: " << expression);
        const refusal got = refused(expression);
        CHECK(got.kind == meios::eval_failure_kind::error);
        CHECK(got.message.find("nothing in scope binds '" + std::string(expression.substr(0, expression.find('('))) + "'") != std::string::npos);
    }
}

TEST_CASE("a function read under a namespace without a call refuses", "[native][constants]")
{
    CHECK(refused("math.sqrt").message.find("'math.sqrt' names a function") != std::string::npos);
    CHECK(refused("python.min").message.find("'python.min' names a function") != std::string::npos);
    CHECK(refused("python.True").kind == meios::eval_failure_kind::unsupported);
}

TEST_CASE("a property of a constant's or a namespace's name shadows the global", "[native][constants]")
{
    meios::eval_scope scope;
    scope.set("e", meios::value{std::int64_t{5}});
    scope.set("inf", meios::value{std::int64_t{6}});
    scope.set("math", meios::value{std::int64_t{7}});
    CHECK(rendered("e", scope) == "5");
    CHECK(rendered("inf + 1", scope) == "7");
    CHECK(rendered("math", scope) == "7");
    CHECK(rendered("tau", scope) == "6.283185307179586");
    CHECK(refused("math.pi", scope).kind == meios::eval_failure_kind::unsupported);
}

TEST_CASE("an argument named after a namespace does not hide it from a property expression", "[native][constants]")
{
    meios::eval_scope scope;
    scope.arguments().set("math", meios::value{std::string("1")});
    CHECK(rendered("math.pi", scope) == "3.141592653589793");
}
