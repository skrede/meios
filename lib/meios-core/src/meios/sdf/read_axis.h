#ifndef HPP_GUARD_MEIOS_SDF_READ_AXIS_H
#define HPP_GUARD_MEIOS_SDF_READ_AXIS_H

#include "sdf_detail.h"

#include "meios/records/joint.h"
#include "meios/records/joint_extras.h"

#include <pugixml.hpp>

namespace meios::detail
{

// For a joint that moves: its axis as a unit vector in the frame it is written in, its limits, its dynamics and its mimic. False after a
// refusal, after every fault of the axis was reported.
bool read_sdf_axis(pugi::xml_node node, joint<double> &out, const sdf_input &in);

// A bound that is not written is the infinite one the specification names, with its flag set. False after a refusal.
bool read_sdf_limits(pugi::xml_node axis, joint_limits<double> &out, const sdf_input &in);

}

#endif
