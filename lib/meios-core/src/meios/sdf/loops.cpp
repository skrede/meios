#include "loops.h"
#include "re_express.h"

#include "meios/math/transform.h"

#include <vector>
#include <cstddef>
#include <optional>

namespace meios::detail
{

namespace
{

loop_kind kind_of(joint_kind kind)
{
    switch(kind)
    {
        case joint_kind::fixed:
            return loop_kind::fixed;
        case joint_kind::revolute:
        case joint_kind::continuous:
            return loop_kind::hinge;
        case joint_kind::prismatic:
            return loop_kind::slider;
        case joint_kind::ball:
            return loop_kind::ball;
        // SDF has no joint of these kinds.
        case joint_kind::floating:
        case joint_kind::planar:
            break;
    }
    return loop_kind::fixed;
}

}

std::vector<loop_constraint<double>> sdf_loops(const sdf_frame_graph &graph, const sdf_joint_graph &tree, const std::vector<joint<double>> &joints)
{
    std::vector<loop_constraint<double>> out;
    for(const joint<double> &one : joints)
    {
        if(!one.closes_loop)
            continue;
        const std::size_t at         = graph.find(one.name).value();
        const transform<double> held = sdf_expressed(graph, at, std::nullopt, tree.frame_of(graph.body(at)));
        out.push_back({one.parent, one.child, one.name, kind_of(one.kind), one.axis, one.origin, held});
    }
    return out;
}

}
