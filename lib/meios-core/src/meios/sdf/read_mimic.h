#ifndef HPP_GUARD_MEIOS_SDF_READ_MIMIC_H
#define HPP_GUARD_MEIOS_SDF_READ_MIMIC_H

#include "sdf_detail.h"

#include "meios/records/joint_extras.h"

#include <pugixml.hpp>

#include <vector>
#include <optional>

namespace meios::detail
{

// Leaves out empty where the axis has no <mimic>. The name of the leader is taken as it is, since the other joints are not
// known yet. False after a refusal.
bool read_sdf_mimic(pugi::xml_node axis, std::optional<mimic> &out, const sdf_input &in);

// Refuses each <mimic> without a leader that moves. The joints are all of a model, and their names differ.
bool check_sdf_mimics(const std::vector<pugi::xml_node> &joints, const sdf_input &in);

}

#endif
