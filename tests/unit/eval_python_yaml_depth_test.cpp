#include "eval_python_fixture.h"

#include <meios/xacro/evaluator_handle.h>

#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <string>
#include <vector>
#include <cstddef>
#include <utility>
#include <string_view>

namespace
{

std::string repeated(std::string_view one, std::size_t times)
{
    std::string text;
    for(std::size_t at = 0; at < times; ++at)
        text += one;
    return text;
}

// Anchor i puts levels[i] levels around an alias to the anchor before it, and the document adds one.
std::string chain(const std::vector<std::size_t> &levels, std::string_view open = "[", std::string_view close = "]")
{
    std::string text;
    for(std::size_t at = 0; at < levels.size(); ++at)
    {
        const std::string name  = "a" + std::to_string(at);
        const std::string inner = at == 0 ? "1" : "*a" + std::to_string(at - 1);
        text += name + ": &" + name + " " + repeated(open, levels[at]) + inner + repeated(close, levels[at]) + "\n";
    }
    return text;
}

std::string chain(std::size_t anchors, std::string_view open = "[", std::string_view close = "]")
{
    return chain(std::vector<std::size_t>(anchors, 1), open, close);
}

outcome loaded(const std::string &auxiliary, meios::eval_policy policy = meios::eval_policy::fail)
{
    const auto handle = std::make_shared<meios::evaluator_handle>(meios::python_evaluator{});
    return run(span_document("${'full' if xacro.load_yaml('deep.yaml') else 'empty'}"), policy, handle, auxiliary);
}

void check_loads(const std::string &auxiliary)
{
    CHECK(leaves(loaded(auxiliary), "<l>full</l>"));
}

void check_refuses(const std::string &auxiliary, meios::eval_policy policy = meios::eval_policy::fail)
{
    const outcome got = loaded(auxiliary, policy);
    REQUIRE_FALSE(got.expanded.has_value());
    CHECK(got.expanded.error().code == meios::diagnostic_code::expansion_budget_exceeded);
    CHECK(got.errors == 1);
    CHECK(got.reported.find("deep.yaml") != std::string::npos);
    CHECK(got.reported.find("128 levels") != std::string::npos);
}

// A repeated key keeps its first place and takes its last value, so the deepest value is the first one walked.
std::string deepest_first(std::size_t anchors, std::size_t levels)
{
    return "top: 0\n" + chain(std::vector<std::size_t>(anchors, levels)) + "top: *a" + std::to_string(anchors - 1) + "\n";
}

}

TEST_CASE("a chain of yaml anchors loads at 128 levels and refuses one level past it", "[eval_python][yaml][bounds]")
{
    const std::pair<std::string_view, std::string_view> kinds[] = {{"[", "]"}, {"{k: ", "}"}};
    for(const auto &[open, close] : kinds)
    {
        INFO("levels of " << open << close);
        check_loads(chain(127, open, close));
        check_refuses(chain(128, open, close));
        check_loads(chain({60, 60, 7}, open, close));
        check_refuses(chain({60, 60, 8}, open, close));
    }
}

TEST_CASE("the yaml depth bound holds where the deepest value is walked first", "[eval_python][yaml][bounds]")
{
    check_loads(deepest_first(127, 1));
    check_refuses(deepest_first(128, 1));
    check_refuses(deepest_first(420, 60));
}

TEST_CASE("a yaml document past the depth bound refuses under every policy", "[eval_python][yaml][bounds]")
{
    for(const meios::eval_policy policy : {meios::eval_policy::fail, meios::eval_policy::warn, meios::eval_policy::skip})
        check_refuses(chain(200), policy);
}
