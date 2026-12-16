#include "yaml_depth_probe.h"
#include "native_yaml_probe.h"

#include <meios/xacro.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <utility>
#include <filesystem>
#include <functional>
#include <string_view>

#ifdef MEIOS_TEST_HAS_YAML

using yaml_depth::chain;
using yaml_depth::repeated;
using native_yaml_test::read;
using native_yaml_test::probe;

namespace
{

constexpr std::size_t bound = 128;

struct shape
{
    std::string_view before;
    std::string_view after;
    std::size_t added;
};

void check_loads(const probe &out, std::size_t depth = bound)
{
    CHECK(out.messages.empty());
    REQUIRE(out.parsed);
    CHECK(out.parsed->depth() == depth);
}

void check_refuses(const probe &out, std::string_view axis = "container depth")
{
    CHECK_FALSE(out.parsed);
    CHECK(out.failure == meios::yaml_failure::exhausted);
    REQUIRE(out.messages.size() == 1);
    CHECK(out.messages.front().find(axis) != std::string::npos);
}

std::string opened_around(std::size_t anchors, const shape &one)
{
    return chain(anchors, "{k: ", "}") + "top:" + std::string(one.before) + "*a" + std::to_string(anchors - 1) + std::string(one.after) + "\n";
}

struct evaluation
{
    meios::value result;
    std::vector<std::string> messages;
};

evaluation evaluate(std::string_view expression, const meios::value &loaded)
{
    native_yaml_test::recorder heard;
    meios::log_sink_f sink{std::ref(heard)};
    meios::eval_scope scope;
    scope.set("d", loaded);
    scope.set("last", *loaded.at("a126"));
    meios::core_evaluator evaluator;
    const meios::value result = evaluator.eval(expression, scope, sink);
    CHECK(evaluator.failed() == !heard.messages.empty());
    return evaluation{result, heard.messages};
}

std::string brackets(std::size_t levels)
{
    return repeated("[", levels) + "1" + repeated("]", levels) + "\n";
}

}

TEST_CASE("a chain of anchors loads at the depth bound and refuses one level past it", "[native][yaml][bounds]")
{
    const std::pair<std::string_view, std::string_view> kinds[] = {{"[", "]"}, {"{k: ", "}"}};
    for(const auto &[open, close] : kinds)
    {
        INFO("levels of " << open << close);
        check_loads(read(chain(127, open, close)));
        check_refuses(read(chain(128, open, close)));
        check_loads(read(chain({60, 60, 7}, open, close)));
        check_refuses(read(chain({60, 60, 8}, open, close)));
    }
}

TEST_CASE("levels opened around an alias count toward the depth bound, and a merge adds none", "[native][yaml][bounds]")
{
    const std::string open  = " " + repeated("[", 63);
    const std::string close = repeated("]", 63);
    const shape shapes[]    = {{" [", "]", 1},          {" {<<: ", ", x: 1}", 0}, {" {<<: {w: ", "}}", 1}, {" {<<: [{w: ", "}]}", 1},
                               {" [[{k: [", "]}]]", 4}, {"\n  ? \n  : ", "", 1},  {open, close, 63}};
    for(const shape &one : shapes)
    {
        INFO("top:" << one.before << "*A" << one.after);
        check_loads(read(opened_around(127 - one.added, one)));
        check_refuses(read(opened_around(128 - one.added, one)));
    }

    std::string merges = "a0: &a0 {k: 1}\n";
    for(std::size_t at = 1; at < 200; ++at)
        merges += "a" + std::to_string(at) + ": &a" + std::to_string(at) + " {<<: *a" + std::to_string(at - 1) + "}\n";
    check_loads(read(merges), 2);
}

TEST_CASE("a document stops at the first value past the depth bound", "[native][yaml][bounds]")
{
    const probe first = read(chain(129));
    const probe later = read(chain(400));

    check_refuses(first);
    check_refuses(later);
    CHECK(later.counters.yaml_nodes == first.counters.yaml_nodes);
}

TEST_CASE("a document's own nesting meets its ceiling first, and raising that ceiling does not raise the depth bound", "[native][yaml][bounds]")
{
    check_loads(read(brackets(64)), 64);
    check_refuses(read(brackets(65)), "auxiliary depth");

    const meios::evaluator_limits raised{0, 200};
    check_loads(read(brackets(128), raised));
    check_refuses(read(brackets(129), raised));
}

TEST_CASE("what an expression makes of a loaded value adds no level to it", "[native][yaml][bounds]")
{
    const probe loaded = read(chain(127));
    check_loads(loaded);

    const std::pair<std::string_view, std::size_t> kept[] = {{"last[0:1]", 127},       {"last + []", 127},    {"last * 2", 127}, {"list(last)", 127}, {"[one for one in last]", 127},
                                                             {"xacro.dotify(d)", 128}, {"list(d.keys())", 1}, {"[last]", 128}};
    for(const auto &[expression, depth] : kept)
    {
        INFO(expression);
        const evaluation out = evaluate(expression, *loaded.parsed);
        CHECK(out.messages.empty());
        CHECK(out.result.depth() == depth);
    }

    for(const std::string_view expression : {"[d]", "dict(a=d)", "[d for one in [1]]"})
    {
        INFO(expression);
        const evaluation out = evaluate(expression, *loaded.parsed);
        REQUIRE(out.messages.size() == 1);
        CHECK(out.messages.front().find("container depth") != std::string::npos);
    }
}

TEST_CASE("a document past the depth bound refuses at the expression that loads it, under every policy", "[native][yaml][bounds]")
{
    const std::string_view body = "\n<link name=\"${'full' if xacro.load_yaml('deep.yaml') else 'empty'}\"/>\n";
    const std::string deep      = chain(std::vector<std::size_t>(110, 60));
    REQUIRE(deep.size() == 14'846);

    for(const meios::eval_policy policy : {meios::eval_policy::fail, meios::eval_policy::warn, meios::eval_policy::skip})
    {
        const yaml_depth::outcome admitted = yaml_depth::expanded(chain({60, 60, 7}), body, policy);
        REQUIRE(admitted.out);
        CHECK(admitted.out->document.find("name=\"full\"") != std::string::npos);

        const yaml_depth::outcome refused = yaml_depth::expanded(deep, body, policy);
        REQUIRE_FALSE(refused.out);
        CHECK(refused.out.error().code == meios::diagnostic_code::expansion_budget_exceeded);
        CHECK(refused.out.error().loc.file == std::filesystem::path("robot.xacro"));
        CHECK(refused.out.error().loc.line == 3);
        REQUIRE(refused.messages.size() == 1);
        CHECK(refused.messages.front().find("container depth") != std::string::npos);
    }
}

#endif
