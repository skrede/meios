#ifndef HPP_GUARD_MEIOS_PROPERTY_LOOP_REFERENCE_H
#define HPP_GUARD_MEIOS_PROPERTY_LOOP_REFERENCE_H

#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <algorithm>

// Says what a valid cut of the loops of a mechanism is, and finds every one by trying all sets of its joints.
namespace loop_reference
{

struct joint
{
    std::string name;
    std::size_t parent;
    std::size_t child;
    bool marked;
};

// The links go by numbers from 1, and the world by 0.
struct mechanism
{
    std::size_t links;
    std::vector<joint> joints;
};

// Tells of each joint whether it belongs to the set. A cut is the set of the joints that hold their child links.
using joint_set = std::vector<bool>;

// The links that the chosen joints join to one, whichever way they lead, or only along them.
inline std::vector<bool> reached(const mechanism &robot, const joint_set &chosen, std::size_t from, bool either_way)
{
    std::vector<bool> out(robot.links + 1, false);
    out[from] = true;
    for(std::size_t round = 0; round < robot.links; ++round)
        for(std::size_t at = 0; at < robot.joints.size(); ++at)
        {
            const auto &[name, parent, child, marked] = robot.joints[at];
            if(chosen[at] && out[parent])
                out[child] = true;
            if(chosen[at] && either_way && out[child])
                out[parent] = true;
        }
    return out;
}

inline bool joined(const mechanism &robot, const joint_set &chosen, const joint &ends)
{
    return reached(robot, chosen, ends.parent, true)[ends.child];
}

// No link has two parent joints, and no joint joins what the others join without it.
inline bool forms_trees(const mechanism &robot, const joint_set &holding)
{
    std::vector<std::size_t> held(robot.links + 1, 0);
    for(std::size_t at = 0; at < robot.joints.size(); ++at)
    {
        joint_set others = holding;
        others[at]       = false;
        if(holding[at] && (++held[robot.joints[at].child] > 1 || joined(robot, others, robot.joints[at])))
            return false;
    }
    return true;
}

// No joint that is cut leaves a part of the robot on nothing.
inline bool spans(const mechanism &robot, const joint_set &holding)
{
    return std::ranges::all_of(robot.joints, [&](const joint &one) { return joined(robot, holding, one); });
}

// No joint without a mark is cut where a marked one of its loop could be: the unmarked ones that hold a link join its two ends.
inline bool honors(const mechanism &robot, const joint_set &holding)
{
    joint_set unmarked = holding;
    for(std::size_t at = 0; at < robot.joints.size(); ++at)
        unmarked[at] = holding[at] && !robot.joints[at].marked;
    return std::ranges::all_of(robot.joints, [&](const joint &one) { return one.marked || joined(robot, unmarked, one); });
}

// Without marks, a joint that is the first to lead to its link holds it, unless the joints before it had joined its two links.
inline bool keeps_order(const mechanism &robot, const joint_set &holding)
{
    joint_set before(holding.size(), false);
    std::vector<bool> met(robot.links + 1, false);
    for(std::size_t at = 0; at < holding.size(); ++at)
    {
        const joint &one = robot.joints[at];
        if(!met[one.child] && holding[at] == joined(robot, before, one))
            return false;
        met[one.child] = true;
        before[at]     = holding[at];
    }
    return true;
}

// The marks are not looked at.
inline std::vector<joint_set> all_cuts(const mechanism &robot)
{
    std::vector<joint_set> out;
    const std::size_t count = robot.joints.size();
    for(std::uint32_t set = 0; set < (std::uint32_t{1} << count); ++set)
    {
        joint_set holding(count);
        for(std::size_t at = 0; at < count; ++at)
            holding[at] = ((set >> at) & 1U) != 0;
        if(forms_trees(robot, holding) && spans(robot, holding))
            out.push_back(holding);
    }
    return out;
}

}

#endif
