#include "tree.h"

#include "meios/records/link.h"

#include "meios/diagnostic/level.h"
#include "meios/diagnostic/log_sink.h"
#include "meios/diagnostic/diagnostic_code.h"
#include "meios/diagnostic/source_location.h"

#include <string>
#include <vector>
#include <cstddef>

namespace meios::cli
{

namespace
{

// Every line repeats the marks of all levels above it, so the drawing grows with the square of its depth.
constexpr std::size_t deepest_drawn = 1000;

bool refused(const link<double> &from, diagnostic_code code, const std::string &reason, log_sink &log)
{
    log.log(level::error, code, from.origin_loc.value_or(source_location{}), "cannot draw the tree below link '" + from.name + "': " + reason);
    return false;
}

std::vector<std::size_t> next_level(const child_map &children, const std::vector<std::size_t> &links, std::vector<bool> &seen)
{
    std::vector<std::size_t> below;
    for(const std::size_t link : links)
        for(const tree_edge &edge : children[link])
            if(!seen[edge.child])
            {
                seen[edge.child] = true;
                below.push_back(edge.child);
            }
    return below;
}

// Each link has one parent in the map, so a walk that comes to a link again on its way down comes to the one it began at.
bool is_drawable_below(const model<double> &robot, const child_map &children, std::size_t root, std::vector<bool> &seen, log_sink &log)
{
    std::vector<std::size_t> level_links{root};
    for(std::size_t depth = 0; !level_links.empty(); ++depth)
    {
        if(seen[root])
            return refused(robot.links[root], diagnostic_code::link_on_cycle, "it is on a cycle", log);
        if(depth > deepest_drawn)
            return refused(robot.links[root], diagnostic_code::unspecified,
                           "it is deeper than " + std::to_string(deepest_drawn) + " levels; --dot writes a robot of any depth", log);
        level_links = next_level(children, level_links, seen);
    }
    return true;
}

}

bool is_drawable(const model<double> &robot, const child_map &children, const std::vector<std::size_t> &roots, log_sink &log)
{
    std::vector<bool> seen(robot.links.size());
    for(const std::size_t root : roots)
        if(!is_drawable_below(robot, children, root, seen, log))
            return false;
    return true;
}

}
