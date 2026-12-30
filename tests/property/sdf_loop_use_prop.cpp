#include "loop_model.h"
#include "loop_reference.h"

#include <rapidcheck.h>
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <string>
#include <vector>
#include <cstddef>
#include <algorithm>

namespace
{

std::size_t joint_named(const mechanism &robot, const std::string &name)
{
    const auto found = std::ranges::find(robot.joints, name, &loop_reference::joint::name);
    RC_ASSERT(found != robot.joints.end());
    return static_cast<std::size_t>(found - robot.joints.begin());
}

// The first joint that the message names from there on.
std::size_t place_of(const mechanism &robot, const std::string &message, std::size_t from)
{
    const std::string opening = "<joint name='";
    const std::size_t begin   = message.find(opening, from) + opening.size();
    return joint_named(robot, message.substr(begin, message.find('\'', begin) - begin));
}

// Does what the message says to cut the ring, either way.
mechanism followed(mechanism robot, const std::string &message, bool by_mark)
{
    const std::size_t late   = place_of(robot, message, 0);
    const std::size_t holder = place_of(robot, message, message.find(ring_text));
    if(by_mark)
    {
        robot.joints[holder].marked = true;
        robot.joints[late].marked   = false;
        return robot;
    }
    RC_ASSERT(holder < late);
    const auto begin = robot.joints.begin();
    std::rotate(begin + static_cast<std::ptrdiff_t>(holder), begin + static_cast<std::ptrdiff_t>(late), begin + static_cast<std::ptrdiff_t>(late) + 1);
    return robot;
}

// Tries each way that an error names, not the first alone: one may take back what another one did.
bool loads_within(std::size_t steps, const mechanism &robot, bool by_mark)
{
    const sdf_reading out = read_mechanism(robot);
    const auto leads_on   = [&](const meios::captured_diagnostic &one)
    { return one.message.find(ring_text) != std::string::npos && loads_within(steps - 1, followed(robot, one.message, by_mark), by_mark); };
    return out.errors == 0 || (steps > 0 && std::ranges::any_of(out.records, leads_on));
}

placement in_world(const sdf_recorder &sink, const std::string &link)
{
    if(link == "world")
        return still;
    for(const meios::joint<double> &one : sink.joints)
        if(one.child == link && !one.closes_loop)
            return composed(in_world(sink, one.parent), placed_by(one.origin));
    const auto root = std::ranges::find(sink.floating_roots, link, &meios::floating_root<double>::link);
    RC_ASSERT(root != sink.floating_roots.end());
    return placed_by(root->initial);
}

void check_place(const placement &found, const placement &truth)
{
    constexpr double tolerance = 1e-9;
    const auto [x, y, z]       = truth.shift;
    RC_ASSERT(std::hypot(found.shift.x - x, found.shift.y - y, found.shift.z - z) < tolerance * std::max(1.0, std::hypot(x, y, z)));
    RC_ASSERT(angle_between(found.turn, truth.turn) < tolerance);
}

// Counts the refused graphs that have a cut.
std::size_t ways_followed(bool by_mark)
{
    std::size_t met  = 0;
    const auto check = [&](const mechanism &robot)
    {
        if(read_mechanism(robot).errors == 0 || loop_reference::valid_cuts(robot).empty())
            return;
        RC_ASSERT(loads_within(robot.joints.size(), robot, by_mark));
        ++met;
    };
    REQUIRE(rc::check("after no more steps than the model has joints", [&] { for_each_graph(0, check); }));
    return met;
}

}

TEST_CASE("a refused model that has a cut loads once its joints stand in an order that the errors lead to", "[sdf][property]")
{
    CHECK(ways_followed(false) > 0);
}

TEST_CASE("a refused model that has a cut loads once joints are marked that the errors name", "[sdf][property]")
{
    CHECK(ways_followed(true) > 0);
}

TEST_CASE("both offsets of each loop lead to where the document has the joint that closes it", "[sdf][property]")
{
    std::size_t met = 0;
    REQUIRE(rc::check("for links and joints that stand anywhere",
                      [&met]
                      {
                          for_each_graph(1,
                                         [&met](const mechanism &robot)
                                         {
                                             const mechanism_places places = drawn_places(robot);
                                             const sdf_recorder sink       = read_mechanism(robot, places).sink;
                                             for(const meios::loop_constraint<double> &one : sink.loops)
                                             {
                                                 const std::size_t at  = joint_named(robot, one.joint);
                                                 const placement truth = composed(places.model, places.joints[at]);
                                                 check_place(composed(in_world(sink, one.parent), placed_by(one.parent_offset)), truth);
                                                 check_place(composed(in_world(sink, one.child), placed_by(one.child_offset)), truth);
                                                 ++met;
                                             }
                                         });
                      }));
    CHECK(met > 0);
}
