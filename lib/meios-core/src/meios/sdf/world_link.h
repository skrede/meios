#ifndef HPP_GUARD_MEIOS_SDF_WORLD_LINK_H
#define HPP_GUARD_MEIOS_SDF_WORLD_LINK_H

#include "sdf_detail.h"

#include "meios/records/link.h"

#include <pugixml.hpp>

#include <vector>
#include <optional>

namespace meios::detail
{

// The empty link that stands for the world, at the first <parent> that names it, or nothing where no joint does. The name is
// reserved, so no link of a document has it.
std::optional<link<double>> sdf_world_link(const std::vector<pugi::xml_node> &joints, const sdf_input &in);

}

#endif
