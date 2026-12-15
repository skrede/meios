#include "string_probe.h"
#include "xacro_include_tree.h"

#include <meios/xacro.h>

#include <meios/io/source_stack.h>

#include <meios/diagnostic/log_sink.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <cstddef>
#include <utility>
#include <string_view>
#include <initializer_list>

namespace
{

using expectation = std::pair<std::string_view, std::string_view>;

void require_renders(std::initializer_list<expectation> cases)
{
    for(const expectation &one : cases)
    {
        INFO("expression: " << one.first);
        const strings::outcome ran = strings::evaluate(std::string(one.first));
        CHECK_FALSE(ran.failed);
        CHECK(ran.rendered == one.second);
    }
}

void require_refuses(meios::eval_failure_kind kind, std::initializer_list<expectation> cases)
{
    for(const expectation &one : cases)
    {
        INFO("expression: " << one.first);
        const strings::outcome ran = strings::evaluate(std::string(one.first));
        CHECK(ran.failed);
        CHECK(ran.kind == kind);
        REQUIRE(ran.messages.size() == 1);
        CHECK(ran.messages.front().find(one.second) != std::string::npos);
    }
}

include_tree::expansion_result expand_body(std::string_view body)
{
    meios::eval_scope scope;
    meios::log_sink silent;
    meios::source_stack sources{};
    return meios::expand(include_tree::robot(body), scope, sources, "robot.xacro", meios::expansion_limits{}, silent);
}

}

TEST_CASE("a bracket list literal is a sequence of its elements in written order", "[native][list]")
{
    const std::pair<std::string_view, std::size_t> sized[] = {{"[]", 0}, {"[1]", 1}, {"[1, ]", 1}, {"[[1], []]", 2}, {"['a', 1, 2.5, None, True, dict(a=1)]", 6}};
    for(const std::pair<std::string_view, std::size_t> &one : sized)
    {
        INFO("expression: " << one.first);
        const meios::value built = strings::evaluated(std::string(one.first));
        CHECK(built.kind() == meios::value_kind::sequence);
        CHECK(built.size() == one.second);
        CHECK_FALSE(built.from_yaml());
    }
    CHECK(strings::joined(strings::evaluated("['b', 'a', 'b']")) == "b|a|b");
    require_renders({{"[1, 2][0]", "1"}, {"[1, 2][-1]", "2"}, {"[1, [2, 3]][1][0]", "2"}, {"[dict(a=1)][0]['a']", "1"}});
    require_renders({{"1 if [] else 2", "2"}, {"1 if [0] else 2", "1"}, {"not []", "True"}});
}

TEST_CASE("membership in a list compares numbers by value and containers by content", "[native][list]")
{
    require_renders({{"'b' in ['a', 'b']", "True"}, {"'c' in ['a', 'b']", "False"}, {"'c' not in ['a', 'b']", "True"}, {"'a' not in ['a', 'b']", "False"}});
    require_renders({{"1 in [1.0]", "True"}, {"True in [1]", "True"}, {"0.0 in [False]", "True"}, {"10**30 in [1, 10**30]", "True"}, {"2 in [1, 3]", "False"}});
    require_renders({{"None in [None]", "True"}, {"None in [0]", "False"}, {"'1' in [1]", "False"}, {"'' in [None]", "False"}});
    require_renders({{"[1] in [[1]]", "True"}, {"[1] in [1]", "False"}, {"[1] in [[1, 1]]", "False"}, {"[1, 2] in [[2, 1]]", "False"}, {"[[]] in [[[]]]", "True"}});
    require_renders({{"dict(a=1, b=2) in [dict(b=2, a=1)]", "True"}, {"dict(a=1) in [dict(a=2)]", "False"}, {"dict(a=1) in [dict(b=1)]", "False"}});
    require_renders({{"1 in []", "False"}, {"1 not in []", "True"}, {"[] in []", "False"}});
}

TEST_CASE("membership reads a loaded list and a split result as it reads a literal", "[native][list]")
{
    require_renders({{"2 in loaded", "True"}, {"3 in loaded", "False"}, {"[1, 2] in [loaded]", "True"}, {"loaded in [[1, 2]]", "True"}});
    require_renders({{"'0.2' in fields", "True"}, {"'b' in 'a b'.split()", "True"}, {"table in [dict(base=1)]", "True"}});
}

TEST_CASE("a malformed list refuses as an error, and an element's refusal is reported once", "[native][list]")
{
    require_refuses(meios::eval_failure_kind::error, {{"[1 2]", ""}, {"[, 1]", ""}, {"[1", "']'"}, {"[1, missing]", "missing"}, {"[[1, missing], 2]", "missing"}});
    require_refuses(meios::eval_failure_kind::unsupported, {{"['a'.upper(), missing]", "upper"}, {"'a' in 5", "membership against an integer"}});
}

TEST_CASE("min and max refuse a single argument whose elements they would have to read", "[native][list]")
{
    require_refuses(meios::eval_failure_kind::unsupported,
                    {{"max([1, 3])", "max() over the elements of a sequence"},
                     {"min([])", "min() over the elements of a sequence"},
                     {"min('a b'.split())", "min() over the elements of a sequence"},
                     {"max(dict(a=1))", "max() over the elements of a mapping"},
                     {"max('abc')", "max() over the elements of a string"},
                     {"min('')", "min() over the elements of a string"},
                     {"python.max('ab')", "max() over the elements of a string"}});
    require_renders({{"max('a')", "a"}, {"min('\xc3\xa9')", "\xc3\xa9"}, {"min(2.0)", "2.0"}, {"max(5)", "5"}, {"max(True)", "True"}, {"max(None)", "None"}});
    require_renders({{"max(1, 3)", "3"}, {"max(True, 0)", "True"}});
}

TEST_CASE("a list crosses a property and answers membership there", "[native][list]")
{
    const std::string held = "<xacro:property name=\"names\" value=\"${['a', 'b']}\"/>";

    CHECK(include_tree::renders_link(expand_body(held + "<link name=\"${'a' in names}\"/>"), "True"));
    CHECK(include_tree::renders_link(expand_body(held + "<link name=\"${names[1]}\"/>"), "b"));
}
