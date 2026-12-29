#ifndef HPP_GUARD_MEIOS_SDF_READ_JOINT_H
#define HPP_GUARD_MEIOS_SDF_READ_JOINT_H

#include "sdf_detail.h"

#include "meios/records/joint.h"

#include <pugixml.hpp>

#include <optional>

namespace meios::detail
{

// Leaves the origin and the two links empty, which are known once the frames of the model are. Empty after a refusal, after
// every fault of the joint was reported.
std::optional<joint<double>> read_sdf_joint(pugi::xml_node node, const sdf_input &in);

}

#endif
