#ifndef HPP_GUARD_MEIOS_SDF_JOINT_RINGS_H
#define HPP_GUARD_MEIOS_SDF_JOINT_RINGS_H

#include "joint_graph.h"

#include <vector>
#include <cstddef>

namespace meios::detail
{

// Tells of each joint, at its place among the count of all nodes, whether other joints lead from its child back to its parent.
// False for a joint with both ends on one link.
std::vector<bool> sdf_joints_on_rings(std::size_t count, const std::vector<sdf_joint_ends> &joints);

}

#endif
