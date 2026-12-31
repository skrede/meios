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
