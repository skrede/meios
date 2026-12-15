#include "string_probe.h"
#include "ceiling_probe.h"

#include "meios/xacro/eval_session.h"

#include <meios/xacro.h>

#include <meios/io/source_stack.h>

#include <meios/diagnostic/diagnostic_code.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string_view>

using meios::detail::container_depth_bound;

namespace
{

ceiling::loaded nested(std::size_t levels, std::string_view open, std::string_view close, meios::eval_policy policy, std::vector<std::string> &messages)
{
    const std::string document = ceiling::wrapped_properties(levels, open, close, "1 if p" + std::to_string(levels) + " else 2");
    ceiling::recorder heard;
    meios::log_sink_f sink{std::ref(heard)};
    meios::eval_scope scope;
    meios::source_stack sources{};
    const meios::expected<meios::expansion, meios::expansion_error> out =
        meios::expand(document, scope, sources, "inline.xacro", meios::expansion_limits{}, policy, nullptr, sink);
    messages = heard.messages;
    return ceiling::loaded{out.has_value(), out ? std::nullopt : std::optional(out.error().code), messages.size()};
}

void require_bounded(std::string_view open, std::string_view close)
{
    for(const meios::eval_policy policy : {meios::eval_policy::fail, meios::eval_policy::warn, meios::eval_policy::skip})
    {
        std::vector<std::string> messages;
        CHECK(nested(container_depth_bound, open, close, policy, messages).rendered);
        CHECK(ceiling::refused_on_depth(nested(container_depth_bound + 1, open, close, policy, messages)));
        REQUIRE(messages.size() == 1);
        CHECK(messages.front().find("container depth") != std::string::npos);
    }
}

meios::eval_scope holding(std::string text)
{
    meios::eval_scope scope;
    scope.set("s", meios::value{std::move(text)});
    return scope;
}

std::size_t bytes_of(const std::string &expression, const meios::eval_scope &scope)
{
    const meios::evaluator_limits defaults;
    meios::detail::eval_session session(defaults);
    CHECK(ceiling::substitute("${" + expression + "}", meios::eval_policy::fail, session, scope).survived);
    return session.counters.bytes;
}

std::size_t steps_of(const meios::value &a, const meios::value &b)
{
    const meios::evaluator_limits defaults;
    meios::detail::eval_session session(defaults);
    meios::eval_scope scope;
    scope.set("a", a);
    scope.set("b", b);
    CHECK(ceiling::substitute("${a in [b]}", meios::eval_policy::fail, session, scope).text == "True");
    return session.counters.steps;
}

meios::value numbered(std::size_t keys, bool reversed)
{
    std::vector<meios::value::entry> entries;
    for(std::size_t at = 0; at < keys; ++at)
        entries.emplace_back("k" + std::to_string(reversed ? keys - 1 - at : at), meios::value{std::int64_t{1}});
    return meios::value::make_mapping(std::move(entries));
}

meios::value doubled(meios::value inner, std::size_t levels)
{
    for(std::size_t at = 0; at < levels; ++at)
        inner = meios::value::make_sequence({inner, inner});
    return inner;
}

}

TEST_CASE("a value's depth is one more than its deepest element", "[native][list][bounds]")
{
    for(const char *scalar : {"1", "1.5", "'a'", "None", "True"})
        CHECK(strings::evaluated(scalar).depth() == 0);
    CHECK(strings::evaluated("[]").depth() == 1);
    CHECK(strings::evaluated("dict()").depth() == 1);
    CHECK(strings::evaluated("[[1], [[2]]]").depth() == 3);
    CHECK(strings::evaluated("dict(a=1, b=[dict(c=[])])").depth() == 4);
    CHECK(strings::evaluated("config").depth() == 2);
    CHECK(strings::evaluated("[config]").depth() == 3);
}

TEST_CASE("a container nested past the depth bound refuses under every policy", "[native][list][bounds]")
{
    require_bounded("[", "]");
    require_bounded("dict(a=", ")");
}

TEST_CASE("a container is charged the bytes of every string it keeps", "[native][list][bounds]")
{
    const meios::eval_scope scope = holding(std::string(100, 'x'));

    CHECK(bytes_of("1 if [s, s, s] else 2", scope) == bytes_of("1 if [1, 1, 1] else 2", scope) + 300);
    CHECK(bytes_of("1 if dict(a=s, b=s) else 2", scope) == bytes_of("1 if dict(a=1, b=1) else 2", scope) + 200);
}

TEST_CASE("string copies past the byte ceiling refuse, and as many numbers do not", "[native][list][bounds]")
{
    const meios::eval_scope scope = holding(std::string(100, 'x'));
    const meios::evaluator_limits lowered{0, 0, 250};

    for(const std::string_view kept : {"[s, s, s]", "dict(a=s, b=s, c=s)"})
    {
        INFO(kept);
        meios::detail::eval_session session(lowered);
        const ceiling::resolved out = ceiling::substitute("${1 if " + std::string(kept) + " else 2}", meios::eval_policy::skip, session, scope);
        CHECK_FALSE(out.survived);
        REQUIRE(out.messages.size() == 1);
        CHECK(out.messages.front().find("byte ceiling") != std::string::npos);
    }
    meios::detail::eval_session session(lowered);
    CHECK(ceiling::substitute("${1 if [1, 2, 3] else 2}", meios::eval_policy::skip, session, scope).survived);
}

TEST_CASE("a comparison is charged the text it reads and the keys it searches", "[native][list][bounds]")
{
    const meios::value brief{std::string("x")};
    const meios::value lengthy{std::string(100'000, 'x')};

    // 200 steps for the two names read and 200 for the text compared.
    CHECK(steps_of(lengthy, lengthy) == steps_of(brief, brief) + 400);
    CHECK(steps_of(numbered(1'000, false), numbered(1'000, true)) > 10 * 1'000);
}

// Both lists share one long text at every one of their 1024 leaves, so a step per visited pair would admit this.
TEST_CASE("comparing two doubled lists over a long text refuses at the step ceiling", "[native][list][bounds]")
{
    const meios::evaluator_limits lowered{0, 0, 0, 0, 100'000};
    meios::detail::eval_session session(lowered);
    meios::eval_scope scope;
    scope.set("a", doubled(meios::value{std::string(100'000, 'x')}, 10));
    const ceiling::resolved out = ceiling::substitute("${a in [a]}", meios::eval_policy::skip, session, scope);

    CHECK_FALSE(out.survived);
    REQUIRE(out.messages.size() == 1);
    CHECK(out.messages.front().find("evaluation step") != std::string::npos);
}
