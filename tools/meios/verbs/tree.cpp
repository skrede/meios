#include "tree.h"
#include "verbs.h"
#include "open_model.h"

#include "meios/model/topology.h"

#include "meios/records/joint.h"
#include "meios/records/floating_root.h"

#include "meios/diagnostic/level.h"
#include "meios/diagnostic/log_sink.h"

#include <string>
#include <vector>
#include <cstddef>
#include <ostream>
#include <optional>
#include <string_view>
#include <unordered_map>
#include <unordered_set>

namespace meios::cli
{

namespace
{

struct joint_ends
{
    std::size_t parent;
    std::size_t child;
};

std::optional<joint_ends> ends_of(const model<double> &robot, const joint<double> &edge)
{
    const std::unordered_map<std::string, int>::const_iterator parent = robot.link_index.find(edge.parent);
    const std::unordered_map<std::string, int>::const_iterator child  = robot.link_index.find(edge.child);
    if(parent == robot.link_index.end() || child == robot.link_index.end())
        return std::nullopt;
    return joint_ends{static_cast<std::size_t>(parent->second), static_cast<std::size_t>(child->second)};
}

}

std::string_view joint_kind_label(joint_kind kind)
{
    switch(kind)
    {
        case joint_kind::fixed:      return "fixed";
        case joint_kind::revolute:   return "revolute";
        case joint_kind::continuous: return "continuous";
        case joint_kind::prismatic:  return "prismatic";
        case joint_kind::floating:   return "floating";
        case joint_kind::planar:     return "planar";
        case joint_kind::ball:       return "ball";
    }
    return "unknown";
}

std::vector<std::size_t> roots_of(const std::vector<int> &parent_of)
{
    std::vector<std::size_t> roots;
    for(std::size_t i = 0; i < parent_of.size(); ++i)
        if(parent_of[i] == -1)
            roots.push_back(i);
    return roots;
}

std::unordered_set<std::string_view> floating_links(const model<double> &robot)
{
    std::unordered_set<std::string_view> names;
    for(const floating_root<double> &root : robot.floating_roots)
        names.insert(root.link);
    return names;
}

child_map build_children(const model<double> &robot, const std::vector<int> &parent_of)
{
    child_map children(robot.links.size());
    for(std::size_t j = 0; j < robot.joints.size(); ++j)
    {
        const std::optional<joint_ends> ends = ends_of(robot, robot.joints[j]);
        if(ends && !robot.joints[j].closes_loop && parent_of[ends->child] == static_cast<int>(ends->parent))
            children[ends->parent].push_back({ends->child, j});
    }
    return children;
}

child_map build_closing(const model<double> &robot)
{
    child_map closing(robot.links.size());
    for(std::size_t j = 0; j < robot.joints.size(); ++j)
        if(robot.joints[j].closes_loop)
            if(const std::optional<joint_ends> ends = ends_of(robot, robot.joints[j]))
                closing[ends->parent].push_back({ends->child, j});
    return closing;
}

int draw(const model<double> &robot, const std::vector<int> &parent_of, const std::vector<std::size_t> &roots, verb_io &io)
{
    const child_map children = build_children(robot, parent_of);
    if(!is_drawable(robot, children, roots, io.log))
        return 1;
    io.out << render_ascii(robot, children, roots);
    return 0;
}

int render_rooted(const model<double> &robot, const std::vector<int> &parent_of,
                  const std::string &root_name, bool dot, verb_io &io)
{
    if(dot)
    {
        io.log.log(level::error, "--root is not supported together with --dot");
        return 1;
    }
    const auto entry = robot.link_index.find(root_name);
    if(entry == robot.link_index.end())
    {
        io.log.log(level::error, "unknown link: " + root_name);
        return 1;
    }
    return draw(robot, parent_of, { static_cast<std::size_t>(entry->second) }, io);
}

int run_tree(const verb_context &ctx, verb_io &io)
{
    const std::optional<opened_model> opened = open_model(ctx, topology_policy::warn, io);
    if(!opened)
        return 1;
    const model<double> &robot = opened->robot;

    log_sink quiet;
    const topology_result topo =
        reconstruct_topology(robot.links, robot.joints, quiet, topology_policy::skip);

    const bool dot = ctx.bool_flags.count("--dot") != 0 && ctx.bool_flags.at("--dot");
    const auto root = ctx.value_flags.find("--root");
    if(root != ctx.value_flags.end() && !root->second.empty())
        return render_rooted(robot, topo.topo.parent_of, root->second, dot, io);

    if(!dot)
        return draw(robot, topo.topo.parent_of, roots_of(topo.topo.parent_of), io);
    io.out << render_dot(robot);
    return 0;
}

}
