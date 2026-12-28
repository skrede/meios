#ifndef HPP_GUARD_MEIOS_SDF_COLLECTOR_H
#define HPP_GUARD_MEIOS_SDF_COLLECTOR_H

#include "walk.h"
#include "sdf_detail.h"

#include "meios/records/extension.h"

#include <pugixml.hpp>

#include <vector>

namespace meios::detail
{

// Takes what the walk found as it stands, in its order. A tree the capture drops has its own warning by then.
std::vector<extension> collect_sdf(const std::vector<sdf_found> &found, const sdf_input &in);

// False where the tree is so deep that the capture may drop it. It may still arrive, when parts of it are left out.
bool sdf_surely_arrives(pugi::xml_node tree);

}

#endif
