#include "ceiling_probe.h"
#include "xacro_include_tree.h"

#include "meios/xacro/eval_session.h"

#include <meios/xacro.h>

#include <meios/io/source_stack.h>

#include <meios/diagnostic/log_sink.h>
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

using code = meios::diagnostic_code;
using expectation = std::pair<std::string_view, std::string_view>;

constexpr std::string_view argument_seams[] = {"$(arg a)", "${xacro.arg('a')}", "$(eval a)"};

struct record
{
    meios::level lvl;
    std::optional<code> refused;
    std::string message;
};

struct recorder
{
    std::vector<record> records;

    void operator()(meios::level lvl, const std::string &message) { records.push_back({lvl, std::nullopt, message}); }
    void operator()(meios::level lvl, const meios::source_location &, const std::string &message) { records.push_back({lvl, std::nullopt, message}); }
    void operator()(meios::level lvl, code one, const meios::source_location &, const std::string &message) { records.push_back({lvl, one, message}); }
};

struct run
{
    include_tree::expansion_result out;
    std::vector<record> records;

    bool refused_once(code expected, std::string_view phrase) const
    {
        return !out.has_value() && out.error().code == expected && records.size() == 1 && records.front().refused == expected
            && records.front().message.find(phrase) != std::string::npos;
    }
};

run expanded(std::string_view body, const std::optional<meios::value> &argument = std::nullopt, meios::eval_policy policy = meios::eval_policy::fail)
{
    recorder heard;
    meios::log_sink_f sink{std::ref(heard)};
    meios::eval_scope scope;
    if(argument)
        scope.arguments().set("a", *argument);
    meios::source_stack sources{};
    include_tree::expansion_result out = meios::expand(include_tree::robot(body), scope, sources, "robot.xacro", meios::expansion_limits{}, policy, nullptr, sink);
    return run{std::move(out), heard.records};
}

bool names_link(const run &ran, std::string_view name)
{
    return ran.out.has_value() && include_tree::renders_link(ran.out, name);
}

meios::value list_of(std::size_t count, const std::string &text)
{
    return meios::value::make_sequence(std::vector<meios::value>(count, meios::value{text}));
}

ceiling::resolved written(std::string_view expression)
{
    return ceiling::resolve("${" + std::string(expression) + "}");
}

}

TEST_CASE("a conversion of a container writes the text an attribute gets, cut and padded by code points", "[native][list][text]")
{
    const expectation cases[] = {{"'%s' % dict(a=1)", "{'a': 1}"}, {"'%s' % ['body']", "['body']"}, {"'%r' % [1, 'a']", "[1, 'a']"},
                                 {"'%a' % dict(a='b')", "{'a': 'b'}"}, {"'%5s|' % [1]", "  [1]|"}, {"'%-5s|' % [1]", "[1]  |"},
                                 {"'%.2s|' % [1, 2]", "[1|"}, {"'%s %s' % ([1], dict())", "[1] {}"}, {"'abc' % [1]", "abc"}};
    for(const expectation &one : cases)
    {
        INFO("expression: " << one.first);
        CHECK(written(one.first).text == one.second);
    }
    for(const std::string_view refused : {"'%d' % [1]", "'%s %s' % [1, 2]", "'%r' % 'a'", "'%a' % 'a'", "'%c' % ['a']"})
    {
        INFO("expression: " << refused);
        CHECK_FALSE(written(refused).survived);
    }
}

TEST_CASE("an argument holding a container is read as its text by every command and by xacro.arg", "[native][list][text]")
{
    for(const std::string_view seam : argument_seams)
    {
        INFO("seam: " << seam);
        const std::string link = "<link name=\"l" + std::string(seam) + "\"/>";
        CHECK(names_link(expanded("<xacro:arg name=\"a\" default=\"${[1, 'b']}\"/>" + link), "l[1, 'b']"));
        CHECK(names_link(expanded("<xacro:arg name=\"a\" default=\"${dict(k=[])}\"/>" + link), "l{'k': []}"));
    }
}

TEST_CASE("an argument holding a non-ASCII string in a container refuses under the code of each way to read it", "[native][list][text]")
{
    const code codes[] = {code::unresolved_arg, code::unsupported_expression, code::expression_error};
    for(std::size_t at = 0; at < std::size(argument_seams); ++at)
    {
        INFO("seam: " << argument_seams[at]);
        const run ran = expanded("<link name=\"" + std::string(argument_seams[at]) + "\"/>", list_of(1, "caf\xC3\xA9"));
        CHECK(ran.refused_once(codes[at], "non-ASCII"));
        CHECK(ran.records.front().message.find("caf") == std::string::npos);
    }
}

TEST_CASE("a conversion and a message helper refuse a container holding a non-ASCII string", "[native][list][text]")
{
    for(const std::string_view expression : {"'%s' % [v]", "'%r' % [v]", "'%a' % [v]", "'%.1s' % [v]", "xacro.message([v])", "xacro.warning('w', dict(k=v))", "xacro.fatal([v])"})
    {
        INFO("expression: " << expression);
        const run ran = expanded("<xacro:property name=\"v\" value=\"caf\xC3\xA9\"/><link name=\"${" + std::string(expression) + "}\"/>");
        CHECK(ran.refused_once(code::unsupported_expression, "non-ASCII"));
        CHECK(ran.records.front().message.find("caf") == std::string::npos);
    }
}

TEST_CASE("an argument whose text passes the string-length ceiling refuses once wherever it is read", "[native][list][text]")
{
    const meios::value wide = list_of(2, std::string(600'000, 'x'));
    for(const std::string_view seam : argument_seams)
    {
        for(const meios::eval_policy policy : {meios::eval_policy::fail, meios::eval_policy::warn, meios::eval_policy::skip})
        {
            INFO("seam: " << seam);
            CHECK(expanded("<link name=\"" + std::string(seam) + "\"/>", wide, policy).refused_once(code::expansion_budget_exceeded, "string length"));
        }
    }
}

TEST_CASE("a message helper writes a container as its text", "[native][list][text]")
{
    const run ran = expanded("<link name=\"l${xacro.message([1, 'a'], dict(k=None))}\"/>");
    CHECK(names_link(ran, "l"));
    REQUIRE(ran.records.size() == 1);
    CHECK(ran.records.front().message == "[1, 'a'] {'k': None}");
    CHECK(expanded("${xacro.fatal([1])}").refused_once(code::expression_error, "[1]"));
    CHECK(expanded("${xacro.message('a', color=[1])}").refused_once(code::expression_error, "a color is named by a scalar"));
}

TEST_CASE("a container in element text writes its text, alone and between other text", "[native][list][text]")
{
    const run ran = expanded("<note>${[1, [2.0]]}</note><note>between ${[]} and ${dict(a=None)}</note>");
    REQUIRE(ran.out.has_value());
    CHECK(ran.out->document.find("<note>[1, [2.0]]</note>") != std::string::npos);
    CHECK(ran.out->document.find("<note>between [] and {'a': None}</note>") != std::string::npos);
}

TEST_CASE("a name that is a collection keeps refusing", "[native][list][text]")
{
    for(const std::string_view body : {"<xacro:element xacro:name=\"${['a']}\"/>", "<xacro:property name=\"${['a']}\" value=\"1\"/>",
                                       "<xacro:include filename=\"w.xacro\" ns=\"${['a']}\"/>", "<xacro:include filename=\"${['w.xacro']}\"/>",
                                       "<xacro:include filename=\"${[]}\" optional=\"true\"/>", "<xacro:include filename=\"${dict(a='w.xacro')}\"/>",
                                       "<xacro:property name=\"p\" value=\"${['w.xacro']}\"/><xacro:include filename=\"${p}\"/>"})
    {
        for(const meios::eval_policy policy : {meios::eval_policy::fail, meios::eval_policy::warn, meios::eval_policy::skip})
        {
            INFO("body: " << body);
            CHECK(expanded(body, std::nullopt, policy).refused_once(code::xacro_structural_error, ""));
        }
    }
}

TEST_CASE("an include pattern opening with a bracket is still a pattern", "[native][list][text]")
{
    const run ran = expanded("<xacro:include filename=\"${'[ab].xacro'}\"/><link name=\"l\"/>");
    CHECK(names_link(ran, "l"));
}
