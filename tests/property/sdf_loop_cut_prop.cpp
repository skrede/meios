#include "loop_model.h"
#include "loop_reference.h"

#include <rapidcheck.h>
#include <catch2/catch_test_macros.hpp>

#include <vector>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <algorithm>

using loop_reference::joint_set;

namespace
{

struct tally
{
    std::size_t refused;
    std::size_t accepted;
    std::size_t dishonored;
};

// The best cut that there is: one that honors the marks if any does, and else one that is valid without them.
void check_accepted(const sdf_reading &out, const mechanism &robot, const std::vector<joint_set> &cuts, tally &seen)
{
    const joint_set holding = cut_found(out.sink, robot);
    const auto honoring     = [&robot](const joint_set &one) { return loop_reference::honors(robot, one); };
    RC_ASSERT(std::ranges::find(cuts, holding) != cuts.end());
    RC_ASSERT((honoring(holding) || std::ranges::none_of(cuts, honoring)));
    seen.dishonored += static_cast<std::size_t>(!honoring(holding));
    std::vector<std::int32_t> without_effect;
    for(std::size_t at = 0; at < holding.size(); ++at)
        if(holding[at] && robot.joints[at].marked)
            without_effect.push_back(static_cast<std::int32_t>(at + 2));
    RC_ASSERT(lines_of(out) == without_effect);
    RC_ASSERT(coded(out, meios::diagnostic_code::extension_ignored) == without_effect.size());
}

}

TEST_CASE("a model loads if it has a cut that turns no joint round, and is refused if it has none", "[sdf][property]")
{
    tally seen{};
    const auto judged = [&seen](const mechanism &robot)
    {
        const sdf_reading out             = read_mechanism(robot);
        const std::vector<joint_set> cuts = loop_reference::all_cuts(robot);
        RC_ASSERT((out.errors > 0) == cuts.empty());
        ++(cuts.empty() ? seen.refused : seen.accepted);
        if(cuts.empty())
            RC_ASSERT(coded(out, meios::diagnostic_code::multiple_parents) == out.records.size());
        else
            check_accepted(out, robot, cuts, seen);
    };
    REQUIRE(rc::check("as a search through all cuts has it", [&judged] { for_each_graph(drawn_count(0, 5), judged); }));
    CHECK((seen.refused > 0 && seen.accepted > 0 && seen.dishonored > 0));
}

TEST_CASE("every valid cut can be had by marks", "[sdf][property]")
{
    REQUIRE(rc::check("on the joints that are to close loops",
                      []
                      {
                          mechanism robot = drawn_mechanism(0);
                          for(const joint_set &wanted : loop_reference::all_cuts(robot))
                          {
                              for(std::size_t at = 0; at < wanted.size(); ++at)
                                  robot.joints[at].marked = !wanted[at];
                              const sdf_reading out = read_mechanism(robot);
                              RC_ASSERT(out.records.empty());
                              RC_ASSERT(cut_found(out.sink, robot) == wanted);
                          }
                      }));
}

TEST_CASE("without marks the cut is the one that the page on SDF describes", "[sdf][property]")
{
    std::size_t cut_anew = 0;
    std::size_t refused  = 0;
    const auto described = [&cut_anew, &refused](const mechanism &robot)
    {
        const sdf_reading out                   = read_mechanism(robot);
        const std::optional<joint_set> expected = loop_reference::documented_cut(robot);
        RC_ASSERT((out.errors > 0) == !expected.has_value());
        if(expected)
            RC_ASSERT(cut_found(out.sink, robot) == *expected);
        else
            ++refused;
        cut_anew += static_cast<std::size_t>(expected && !loop_reference::cut_in_order(robot).left_over.empty());
    };
    REQUIRE(rc::check("in the order of the document, and anew where that order leaves a joint over", [&described] { for_each_graph(0, described); }));
    CHECK((cut_anew > 0 && refused > 0));
}
