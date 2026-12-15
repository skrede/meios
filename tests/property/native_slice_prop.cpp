#include <meios/xacro.h>

#include <rapidcheck.h>
#include <catch2/catch_test_macros.hpp>

#include <limits>
#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <optional>

namespace
{

using numbers = std::vector<std::int64_t>;

numbers list()
{
    return *rc::gen::resize(12, rc::gen::container<numbers>(rc::gen::inRange<std::int64_t>(-50, 50)));
}

// Mostly near the list, where every case of the clamping lies, and at times as far as 64 bits reach.
std::optional<std::int64_t> bound()
{
    using limits = std::numeric_limits<std::int64_t>;
    if(*rc::gen::weightedElement<bool>({{1, true}, {4, false}}))
        return std::nullopt;
    return *rc::gen::weightedOneOf<std::int64_t>(
        {{9, rc::gen::inRange<std::int64_t>(-15, 16)}, {1, rc::gen::arbitrary<std::int64_t>()}, {1, rc::gen::element(limits::min(), limits::max())}});
}

std::string written(std::optional<std::int64_t> one)
{
    return one ? std::to_string(*one) : std::string();
}

numbers evaluated(const std::string &expression, const numbers &items)
{
    std::vector<meios::value> held;
    for(const std::int64_t item : items)
        held.push_back(meios::value{item});
    meios::eval_scope scope;
    scope.set("x", meios::value::make_sequence(std::move(held)));
    meios::core_evaluator evaluator;
    meios::log_sink sink;
    const meios::value result = evaluator.eval(expression, scope, sink);
    RC_ASSERT_FALSE(evaluator.failed());
    RC_ASSERT(result.kind() == meios::value_kind::sequence);
    numbers out;
    for(std::size_t at = 0; at < result.size(); ++at)
        out.push_back(result.at(at)->integer().value());
    return out;
}

// Whether a slice takes the element at `index`, said without arithmetic on a step or on a bound past the list.
struct reach
{
    reach(std::optional<std::int64_t> bounded, std::int64_t extent)
        : limit(bounded), from_end(bounded && *bounded < 0 && *bounded >= -extent ? extent : 0)
    {
    }

    bool at_or_after(std::int64_t index) const { return !limit || index >= *limit + from_end; }

    bool at_or_before(std::int64_t index) const { return !limit || index <= *limit + from_end; }

    std::optional<std::int64_t> limit;
    std::int64_t from_end;
};

numbers enumerated(const numbers &items, std::optional<std::int64_t> start, std::optional<std::int64_t> stop, std::int64_t step)
{
    const auto extent = static_cast<std::int64_t>(items.size());
    const reach first(start, extent), last(stop, extent);
    const std::uint64_t stride = step < 0 ? std::uint64_t{0} - static_cast<std::uint64_t>(step) : static_cast<std::uint64_t>(step);
    std::uint64_t passed       = 0;
    numbers out;
    for(std::int64_t nth = 0; nth < extent; ++nth)
    {
        const std::int64_t index = step < 0 ? extent - 1 - nth : nth;
        const bool begun         = step < 0 ? first.at_or_before(index) : first.at_or_after(index);
        const bool ended         = stop && (step < 0 ? last.at_or_before(index) : last.at_or_after(index));
        if(begun && !ended && passed++ % stride == 0)
            out.push_back(items[static_cast<std::size_t>(index)]);
    }
    return out;
}

void check_enumeration()
{
    const numbers items                     = list();
    const std::optional<std::int64_t> start = bound();
    const std::optional<std::int64_t> stop  = bound();
    const std::optional<std::int64_t> step  = bound();
    RC_PRE(step != std::optional<std::int64_t>(0));
    const numbers sliced = evaluated("x[" + written(start) + ":" + written(stop) + ":" + written(step) + "]", items);
    RC_TAG(step.value_or(1) < 0 ? "backward" : "forward", sliced.empty() ? "nothing taken" : "something taken");
    RC_ASSERT(sliced == enumerated(items, start, stop, step.value_or(1)));
}

void check_rejoining()
{
    const numbers items  = list();
    const std::string at = written(bound().value_or(0));
    RC_ASSERT(evaluated("x[:" + at + "] + x[" + at + ":]", items) == items);
}

}

TEST_CASE("a slice takes what enumerating the indices takes", "[native][property][slice]")
{
    REQUIRE(rc::check("a slice equals the elements its bounds and step reach, in their order", check_enumeration));
    REQUIRE(rc::check("a list split at any index rejoins to itself", check_rejoining));
}
