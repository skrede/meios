#ifndef HPP_GUARD_MEIOS_PROPERTY_LOOP_REFERENCE_H
#define HPP_GUARD_MEIOS_PROPERTY_LOOP_REFERENCE_H

#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <optional>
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

// The cut by the order of the document, and the joints that this order leaves over.
struct ordered_cut
{
    joint_set holding;
    std::vector<std::size_t> left_over;
};

inline ordered_cut cut_in_order(const mechanism &robot)
{
    ordered_cut out{joint_set(robot.joints.size(), false), {}};
    std::vector<bool> held(robot.links + 1, false);
    for(std::size_t at = 0; at < robot.joints.size(); ++at)
    {
        const joint &one = robot.joints[at];
        if(joined(robot, out.holding, one))
            continue;
        if(held[one.child])
            out.left_over.push_back(at);
        else
            out.holding[at] = held[one.child] = true;
    }
    std::erase_if(out.left_over, [&](std::size_t at) { return joined(robot, out.holding, robot.joints[at]); });
    return out;
}

// Again and again, the first joint that leads from a link reached so far to one that is not holds the latter.
inline joint_set grown_from(const mechanism &robot, std::size_t start)
{
    joint_set out(robot.joints.size(), false);
    std::vector<bool> met(robot.links + 1, false);
    met[start]       = true;
    const auto leads = [&met](const joint &one) { return met[one.parent] && !met[one.child]; };
    for(auto next = std::ranges::find_if(robot.joints, leads); next != robot.joints.end(); next = std::ranges::find_if(robot.joints, leads))
    {
        out[static_cast<std::size_t>(next - robot.joints.begin())] = true;
        met[next->child]                                           = true;
    }
    return out;
}

// The one cut that docs/sdf-profile.md describes for joints without marks, or nothing where it has the document refused.
inline std::optional<joint_set> documented_cut(const mechanism &robot)
{
    ordered_cut out = cut_in_order(robot);
    const joint_set all(robot.joints.size(), true);
    for(const std::size_t over : out.left_over)
    {
        const std::vector<bool> group = reached(robot, all, robot.joints[over].parent, true);
        std::size_t start             = 0;
        while(start <= robot.links && !(group[start] && reached(robot, all, start, false) == group))
            ++start;
        if(start > robot.links)
            return std::nullopt;
        const joint_set tree = grown_from(robot, start);
        for(std::size_t at = 0; at < tree.size(); ++at)
            if(group[robot.joints[at].child])
                out.holding[at] = tree[at];
    }
    return out.holding;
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
