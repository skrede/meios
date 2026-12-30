#ifndef HPP_GUARD_MEIOS_PROPERTY_LOOP_MODEL_H
#define HPP_GUARD_MEIOS_PROPERTY_LOOP_MODEL_H

#include "loop_reference.h"
#include "sdf_model_text.h"
#include "sdf_model_truth.h"

#include "../unit/sdf_fixture.h"
#include "../unit/sdf_joint_text.h"

#include <rapidcheck.h>

#include <string>
#include <vector>
#include <cstddef>
#include <algorithm>

namespace
{

using loop_reference::mechanism;

const std::string ring_text = "; to cut the ring of joints through ";

inline std::string name_of(std::size_t link)
{
    return link == 0 ? "world" : "x" + std::to_string(link);
}

// Up to five links and seven joints. Of each four joints about as many as given are marked.
inline mechanism drawn_mechanism(std::size_t marked)
{
    mechanism out{drawn_count(2, 6), {}};
    for(std::size_t left = drawn_count(1, 8); left > 0; --left)
    {
        const std::size_t child = drawn_count(1, out.links + 1);
        const std::size_t other = drawn_count(0, out.links);
        out.joints.push_back({"j" + std::to_string(left), other < child ? other : other + 1, child, drawn_count(0, 4) < marked});
    }
    return out;
}

// Where the model, its links from the second entry on, and its joints stand. The joints are measured in their child links.
struct mechanism_places
{
    placement model;
    std::vector<placement> links;
    std::vector<placement> joints;
};

inline mechanism_places drawn_places(const mechanism &robot)
{
    mechanism_places out{drawn_near(still), {still}, {}};
    for(std::size_t at = 0; at < robot.links; ++at)
        out.links.push_back(drawn_near(still));
    for(const loop_reference::joint &one : robot.joints)
        out.joints.push_back(drawn_near(out.links[one.child]));
    return out;
}

// Each joint stands on a line of its own, from the second one on.
inline std::string written(const mechanism &robot, const mechanism_places &places)
{
    std::string body = pose_text(places.model);
    for(std::size_t at = 1; at <= robot.links; ++at)
        body += link_text(name_of(at), pose_text(places.links[at]));
    for(std::size_t at = 0; at < robot.joints.size(); ++at)
    {
        const auto &[name, parent, child, marked] = robot.joints[at];
        const std::string pose                    = pose_text(relative(places.links[child], places.joints[at]));
        body += '\n' + on_one_line(name, name_of(parent), name_of(child), "fixed", pose + (marked ? loop_mark : std::string()));
    }
    return in_model(body);
}

inline sdf_reading read_mechanism(const mechanism &robot, const mechanism_places &places)
{
    const std::string text = written(robot, places);
    RC_LOG(text);
    sdf_reading out = read_sdf(text);
    for(const meios::captured_diagnostic &one : out.records)
        RC_LOG(one.message);
    RC_ASSERT(out.sink.calls.empty() == (out.errors > 0));
    return out;
}

inline sdf_reading read_mechanism(const mechanism &robot)
{
    return read_mechanism(robot, {still, std::vector<placement>(robot.links + 1, still), std::vector<placement>(robot.joints.size(), still)});
}

// The cut of a model that arrived, in which each joint has the ends that the text gives it.
inline loop_reference::joint_set cut_found(const sdf_recorder &sink, const mechanism &robot)
{
    RC_ASSERT(sink.joints.size() == robot.joints.size());
    loop_reference::joint_set holding;
    for(const loop_reference::joint &one : robot.joints)
    {
        const auto found = std::ranges::find(sink.joints, one.name, &meios::joint<double>::name);
        RC_ASSERT(found != sink.joints.end());
        RC_ASSERT(found->parent == name_of(one.parent));
        RC_ASSERT(found->child == name_of(one.child));
        RC_ASSERT(std::ranges::count(sink.loops, one.name, &meios::loop_constraint<double>::joint) == (found->closes_loop ? 1 : 0));
        holding.push_back(!found->closes_loop);
    }
    return holding;
}

// Many in each case of a property, so that one run meets the rare graphs as well. A failure shrinks worse for it.
void for_each_graph(std::size_t marked, const auto &check)
{
    for(std::size_t round = 0; round < 20; ++round)
        check(drawn_mechanism(marked));
}

}

#endif
