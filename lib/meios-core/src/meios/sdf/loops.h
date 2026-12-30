#ifndef HPP_GUARD_MEIOS_SDF_LOOPS_H
#define HPP_GUARD_MEIOS_SDF_LOOPS_H

#include "frame_graph.h"
#include "joint_graph.h"

#include "meios/records/joint.h"
#include "meios/records/loop_constraint.h"

#include <vector>

namespace meios::detail
{

// One for each joint that is marked as closing a loop, in their order. The joints have to be placed already.
std::vector<loop_constraint<double>> sdf_loops(const sdf_frame_graph &graph, const sdf_joint_graph &tree, const std::vector<joint<double>> &joints);

}

#endif
