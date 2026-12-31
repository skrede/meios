#ifndef HPP_GUARD_MEIOS_SDF_JOINT_RINGS_H
#define HPP_GUARD_MEIOS_SDF_JOINT_RINGS_H

#include "link_sets.h"

#include <vector>
#include <cstddef>

namespace meios::detail
{

// A number for each link that two links share if joints lead from each of them to the other one. The numbers are below the count.
std::vector<std::size_t> sdf_rings(std::size_t count, const std::vector<sdf_joint_ends> &joints);

}

#endif
