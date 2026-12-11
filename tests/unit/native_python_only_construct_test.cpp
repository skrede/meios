#include <meios/xacro.h>

#include <meios/io/source_stack.h>

#include <meios/diagnostic/level.h>
#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/diagnostic_code.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <functional>
#include <string_view>
#include <initializer_list>

namespace
{

struct heard
{
    std::vector<meios::diagnostic_code> codes;
    std::vector<std::string> messages;
    int warnings;

    void operator()(meios::level, const std::string &) {}

    void operator()(meios::level, const meios::source_location &, const std::string &) {}

    void operator()(meios::level lvl, meios::diagnostic_code code, const meios::source_location &,
                    const std::string &message)
    {
        if(lvl == meios::level::warn) ++warnings;
        if(lvl != meios::level::error) return;
        codes.push_back(code);
        messages.push_back(message);
    }
};

struct verdict
{
    bool failed;
    meios::eval_failure_kind kind;
    heard log;
    std::string rendered;
};

verdict evaluate(std::string_view expression)
{
    heard log{};
    meios::log_sink_f sink{ std::ref(log) };
    meios::eval_scope scope;
    for(const std::string_view name : { "l", "lambda_x", "fortune", "r1" })
        scope.set(name, meios::value{ std::string("ab") });
    meios::core_evaluator evaluator;
    const meios::value result = evaluator.eval(expression, scope, sink);
    return verdict{ evaluator.failed(), evaluator.failure_kind(), log,
                    meios::render_scalar(result).value_or(std::string()) };
}

bool unsupported_naming(const verdict &got, std::string_view construct)
{
    return got.failed && got.kind == meios::eval_failure_kind::unsupported && got.log.codes.size() == 1
        && got.log.codes.front() == meios::diagnostic_code::unsupported_expression
        && got.log.messages.front().find(construct) != std::string::npos
        && got.log.messages.front().ends_with("— use eval-python");
}

bool refused_with(const verdict &got, meios::diagnostic_code code, std::string_view fragment)
{
    return got.failed && got.log.codes.size() == 1 && got.log.codes.front() == code
        && got.log.messages.front().find(fragment) != std::string::npos;
}

void check_unsupported(std::initializer_list<std::string_view> expressions, std::string_view construct)
{
    for(const std::string_view expression : expressions)
    {
        const verdict got = evaluate(expression);
        INFO(expression << " -> " << (got.log.messages.empty() ? got.rendered : got.log.messages.front()));
        CHECK(unsupported_naming(got, construct));
    }
}

using expansion_result = meios::expected<meios::expansion, meios::expansion_error>;

expansion_result expand_text(std::string_view span, meios::eval_policy policy, heard &log)
{
    meios::log_sink_f sink{ std::ref(log) };
    meios::eval_scope scope;
    meios::source_stack sources;
    const std::string source = R"(<robot xmlns:xacro="http://ros.org/wiki/xacro"><xacro:property name="l" value="ab"/><l>l)"
                             + std::string(span) + "</l></robot>";
    return meios::expand(source, scope, sources, "robot.xacro", meios::expansion_limits{}, policy, {}, sink);
}

}

TEST_CASE("a comprehension or a generator expression refuses as unsupported and suggests eval-python",
          "[native][expression][python_only]")
{
    check_unsupported({ "[x for x in l]", "max(x for x in l)", "(x for x in l)", "[x for x in l if x]" },
                      "comprehension or generator expression");
}

TEST_CASE("a lambda refuses as unsupported and suggests eval-python", "[native][expression][python_only]")
{
    check_unsupported({ "(lambda: 3)()", "lambda x: x", "lambda: l" }, "lambda");
}

TEST_CASE("a name that only begins like a keyword or a prefix still reads as a name", "[native][expression][python_only]")
{
    for(const std::string_view name : { "lambda_x", "fortune", "r1" })
        CHECK(evaluate(name).rendered == "ab");
    CHECK(refused_with(evaluate("format"), meios::diagnostic_code::undefined_property, "'format'"));
}

TEST_CASE("a raw string literal refuses as unsupported and suggests eval-python", "[native][expression][python_only]")
{
    check_unsupported({ "r'a'", "R\"a\"", "r'a\\'b'", "r'''a'''", "'x' + r'a'" }, "raw string literal");
    CHECK(refused_with(evaluate("r'a"), meios::diagnostic_code::expression_error, "unterminated string in expression: r'a"));
    CHECK(refused_with(evaluate("r'a\nb'"), meios::diagnostic_code::expression_error, "unterminated string in expression: r'a"));
}

TEST_CASE("a triple-quoted literal refuses as unsupported and suggests eval-python", "[native][expression][python_only]")
{
    check_unsupported({ "'''a'''", "\"\"\"a\"\"\"", "'''a\nb'''", "'''a\rb'''", "'''a\\'b'''" },
                      "triple-quoted string literal");
    CHECK(refused_with(evaluate("'''a"), meios::diagnostic_code::expression_error, "unterminated string in expression"));
    CHECK(refused_with(evaluate("'''a\\'''"), meios::diagnostic_code::expression_error, "unterminated string in expression"));
}

TEST_CASE("string literals written side by side refuse as unsupported and suggest eval-python",
          "[native][expression][python_only]")
{
    check_unsupported({ "'a' 'b'", "'a' \"b\"", "'a''b'", "('a' 'b')", "'a' r'b'", "'a' 'b\\n'" }, "side by side");
}

TEST_CASE("bytes, escapes and an empty literal keep their readings", "[native][expression][python_only]")
{
    for(const std::string_view bytes : { "b'a'", "rb'a'" })
        CHECK(refused_with(evaluate(bytes), meios::diagnostic_code::expression_error, "the bytes literal"));
    CHECK(refused_with(evaluate("'a\\n'"), meios::diagnostic_code::unsupported_expression,
                       "unsupported expression at ''a\\n''"));
    CHECK(evaluate("''").rendered.empty());
    CHECK(evaluate("'' + 'a'").rendered == "a");
}

TEST_CASE("a lenient policy leaves a Python-only form in the output", "[native][expression][python_only]")
{
    for(const meios::eval_policy policy : { meios::eval_policy::warn, meios::eval_policy::skip })
        for(const std::string_view span : { "${[x for x in l]}", "${(lambda: 3)()}", "${r'a'}", "${'''a'''}",
                                            "${'a' 'b'}", "${\"\"\"a\nb\"\"\"}" })
        {
            INFO(span);
            heard log{};
            const expansion_result out = expand_text(span, policy, log);
            REQUIRE(out.has_value());
            CHECK(out->document.find("l" + std::string(span)) != std::string::npos);
            CHECK(log.codes.empty());
            CHECK(log.warnings == (policy == meios::eval_policy::warn ? 1 : 0));
        }
}
