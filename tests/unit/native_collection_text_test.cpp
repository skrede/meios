#include "ceiling_probe.h"
#include "xacro_include_tree.h"

#include "meios/xacro/eval_session.h"

#include <meios/xacro.h>

#include <meios/io/source_stack.h>

#include <meios/diagnostic/diagnostic_code.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <utility>
#include <optional>
#include <functional>
#include <string_view>

namespace
{

constexpr meios::eval_policy policies[] = {meios::eval_policy::fail, meios::eval_policy::warn, meios::eval_policy::skip};

const std::string accented = "caf\xC3\xA9";

meios::value list_of(std::string text)
{
    return meios::value::make_sequence({meios::value{std::move(text)}});
}

meios::value keyed(const std::string &key, meios::value held)
{
    std::vector<meios::value::entry> entries;
    entries.emplace_back(key, std::move(held));
    return meios::value::make_mapping(std::move(entries)).with_yaml_origin();
}

ceiling::resolved written(std::string_view raw, const meios::value &held = meios::value{}, meios::eval_policy policy = meios::eval_policy::fail)
{
    const meios::evaluator_limits defaults;
    meios::detail::eval_session session(defaults);
    meios::eval_scope scope;
    scope.set("v", held);
    return ceiling::substitute(raw, policy, session, scope);
}

void require_quoted(std::string text, std::string_view expected)
{
    const ceiling::resolved out = written("${v}", list_of(std::move(text)));
    CHECK(out.survived);
    CHECK(out.text == expected);
}

void require_unspelled(std::string_view expression, const meios::value &held)
{
    INFO("expression: " << expression);
    const std::string span       = "${" + std::string(expression) + "}";
    const ceiling::resolved out = written(span, held);
    CHECK_FALSE(out.survived);
    REQUIRE(out.messages.size() == 1);
    CHECK(out.messages.front().find("non-ASCII") != std::string::npos);
    CHECK(out.messages.front().find("use eval-python") != std::string::npos);
    CHECK(out.messages.front().find("caf") == std::string::npos);
    CHECK(written(span, held, meios::eval_policy::skip).text == span);
}

std::string doubled(std::size_t levels)
{
    std::string body = "<xacro:property name=\"x0\" value=\"${[1]}\"/>";
    for(std::size_t at = 1; at <= levels; ++at)
        body += "<xacro:property name=\"x" + std::to_string(at) + "\" value=\"${[x" + std::to_string(at - 1) + ", x" + std::to_string(at - 1) + "]}\" lazy_eval=\"false\"/>";
    return include_tree::robot(body + "<link name=\"${x" + std::to_string(levels) + "}\"/>");
}

}

TEST_CASE("a list and a mapping are written with Python's spelling, whole and between other text", "[native][list][text]")
{
    const std::pair<std::string_view, std::string_view> cases[] = {
        {"[[1, [2, []]], dict(a=[1], b=dict(c=None))]", "[[1, [2, []]], {'a': [1], 'b': {'c': None}}]"},
        {"[1, 2.0, 1e3, 1e16, 1e-5, -0.0, True, None, 'a']", "[1, 2.0, 1000.0, 1e+16, 1e-05, -0.0, True, None, 'a']"},
        {"[inf, -inf, nan]", "[inf, -inf, nan]"},
        {"[10**20]", "[100000000000000000000]"},
        {"dict()", "{}"},
        {"[]", "[]"},
        {"[1, ]", "[1]"},
        {"['']", "['']"},
        {"dict(b=1, a=2)", "{'b': 1, 'a': 2}"}};
    for(const std::pair<std::string_view, std::string_view> &one : cases)
    {
        INFO("expression: " << one.first);
        const std::string span = "${" + std::string(one.first) + "}";
        CHECK(written(span).text == one.second);
        CHECK(written("v " + span + " w").text == "v " + std::string(one.second) + " w");
    }
}

TEST_CASE("a key of a loaded mapping is written as the scalar it is", "[native][list][text]")
{
    std::vector<meios::value::entry> entries;
    entries.emplace_back(std::int64_t{1}, meios::value{std::string("b")});
    entries.emplace_back(2.5, meios::value{std::string("c")});
    entries.emplace_back(meios::detail::scalar_key{}, meios::value{true});
    entries.emplace_back("it's", meios::value{});
    CHECK(written("${v}", meios::value::make_mapping(std::move(entries))).text == "{1: 'b', 2.5: 'c', None: True, \"it's\": None}");
}

TEST_CASE("a string in a container takes the quote and the escapes Python gives it", "[native][list][text]")
{
    require_quoted("it's", "[\"it's\"]");
    require_quoted("say \"a\"", "['say \"a\"']");
    require_quoted("a\\b\"c'", "['a\\\\b\"c\\'']");
    require_quoted("a\\b'c", "[\"a\\\\b'c\"]");
    require_quoted("\t\n\r", "['\\t\\n\\r']");
    require_quoted("\x7f\x1f\x01", "['\\x7f\\x1f\\x01']");
    require_quoted(std::string(1, '\0') + " ~", "['\\x00 ~']");
}

TEST_CASE("a non-ASCII string at any depth of a container refuses by name and is never printed", "[native][list][text]")
{
    require_unspelled("v", list_of(accented));
    require_unspelled("[1, [v]]", list_of(accented));
    require_unspelled("dict(a=v)", meios::value{accented});
    require_unspelled("v", keyed(accented, meios::value{true}));
    require_unspelled("v", keyed("a", keyed(accented, meios::value{true})));
    CHECK(written("${v}", meios::value{accented}).text == accented);
    CHECK(written("${v[0]}", list_of(accented)).text == accented);
}

TEST_CASE("a text that doubles with each property refuses while it is written", "[native][list][text]")
{
    for(const meios::eval_policy policy : policies)
    {
        ceiling::recorder heard;
        meios::log_sink_f sink{std::ref(heard)};
        meios::eval_scope scope;
        meios::source_stack sources{};
        const include_tree::expansion_result out =
            meios::expand(doubled(26), scope, sources, "robot.xacro", meios::expansion_limits{}, policy, nullptr, sink);
        REQUIRE_FALSE(out.has_value());
        CHECK(out.error().code == meios::diagnostic_code::expansion_budget_exceeded);
        REQUIRE(heard.messages.size() == 1);
        CHECK(heard.messages.front().find("string length") != std::string::npos);
    }
}

TEST_CASE("a container's text is charged by its nodes, the strings it reads and the bytes it writes", "[native][list][text]")
{
    const meios::evaluator_limits defaults;
    meios::eval_scope scope;
    scope.set("v", meios::value::make_sequence({meios::value{std::string(500'000, 'x')}, meios::value{true}}));
    scope.set("u", meios::value::make_sequence({meios::value{std::string(500'000, 'x')}, meios::value{accented}}));

    meios::detail::eval_session bare(defaults), read(defaults), refused(defaults);
    CHECK(ceiling::substitute("${v}", meios::eval_policy::fail, read, scope).survived);
    CHECK(ceiling::substitute("${v[1]}", meios::eval_policy::fail, bare, scope).survived);
    CHECK_FALSE(ceiling::substitute("${u}", meios::eval_policy::fail, refused, scope).survived);
    CHECK(read.counters.bytes == bare.counters.bytes + std::string_view("['', True]").size() + 500'000);
    CHECK(read.counters.steps > 500);
    CHECK(bare.counters.steps < 100);
    CHECK(refused.counters.steps > 500);
    CHECK(refused.counters.bytes > 500'000);
}
