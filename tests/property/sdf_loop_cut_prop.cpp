#include "loop_model.h"
#include "loop_reference.h"

#include <rapidcheck.h>
#include <catch2/catch_test_macros.hpp>

#include <vector>
#include <cstddef>
#include <cstdint>
#include <algorithm>

using loop_reference::joint_set;

namespace
{

struct tally
{
    std::size_t refused;
    std::size_t accepted;
    std::size_t several_loops;
};

void check_accepted(const sdf_reading &out, const mechanism &robot, const std::vector<joint_set> &valid)
{
    const joint_set holding = cut_found(out.sink, robot);
    RC_ASSERT(std::ranges::find(valid, holding) != valid.end());
    std::vector<std::int32_t> without_effect;
    for(std::size_t at = 0; at < holding.size(); ++at)
        if(holding[at] && robot.joints[at].marked)
            without_effect.push_back(static_cast<std::int32_t>(at + 2));
    RC_ASSERT(lines_of(out) == without_effect);
    RC_ASSERT(coded(out, meios::diagnostic_code::extension_ignored) == without_effect.size());
}

void check_refused(const sdf_reading &out, const mechanism &robot, const std::vector<joint_set> &valid)
{
    RC_ASSERT(coded(out, meios::diagnostic_code::multiple_parents) + coded(out, meios::diagnostic_code::link_on_cycle) == out.records.size());
    if(valid.empty())
        return;
    RC_ASSERT(loop_reference::has_ring(robot));
    RC_ASSERT(coded(out, meios::diagnostic_code::multiple_parents, ring_text) > 0);
}

// Holds a joint that is the first to lead to its link to what the joints before it had joined.
void check_first_joints(const mechanism &robot, const joint_set &holding)
{
    joint_set before(holding.size(), false);
    std::vector<bool> met(robot.links + 1, false);
    for(std::size_t at = 0; at < holding.size(); ++at)
    {
        const loop_reference::joint &one = robot.joints[at];
        if(!met[one.child])
            RC_ASSERT(holding[at] != loop_reference::joined(robot, before, one));
        met[one.child] = true;
        before[at]     = holding[at];
    }
}

}

TEST_CASE("every cut is a valid one, and every refusal has a reason", "[sdf][property]")
{
    tally seen{};
    REQUIRE(rc::check("as a search through all cuts has it",
                      [&seen]
                      {
                          for_each_graph(drawn_count(0, 5),
                                         [&seen](const mechanism &robot)
                                         {
                                             const sdf_reading out              = read_mechanism(robot);
                                             const std::vector<joint_set> valid = loop_reference::valid_cuts(robot);
                                             const bool accepted                = out.errors == 0;
                                             accepted ? check_accepted(out, robot, valid) : check_refused(out, robot, valid);
                                             ++(accepted ? seen.accepted : seen.refused);
                                             seen.several_loops += static_cast<std::size_t>(out.sink.loops.size() > 1);
                                         });
                      }));
    CHECK((seen.accepted > 0 && seen.refused > 0 && seen.several_loops > 0));
}

TEST_CASE("every valid cut can be had by marks", "[sdf][property]")
{
    REQUIRE(rc::check("on the joints that are to close loops",
                      []
                      {
                          mechanism robot = drawn_mechanism(0);
                          for(const joint_set &wanted : loop_reference::valid_cuts(robot))
                          {
                              for(std::size_t at = 0; at < wanted.size(); ++at)
                                  robot.joints[at].marked = !wanted[at];
                              const sdf_reading out = read_mechanism(robot);
                              RC_ASSERT(out.records.empty());
                              RC_ASSERT(cut_found(out.sink, robot) == wanted);
                          }
                      }));
}

TEST_CASE("without marks the first joint that leads to a link holds it", "[sdf][property]")
{
    REQUIRE(rc::check("unless the joints before it had joined its two links",
                      []
                      {
                          for_each_graph(0,
                                         [](const mechanism &robot)
                                         {
                                             const sdf_reading out = read_mechanism(robot);
                                             if(out.errors == 0)
                                                 check_first_joints(robot, cut_found(out.sink, robot));
                                         });
                      }));
}
