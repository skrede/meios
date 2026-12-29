#include "world_link.h"
#include "frame_graph.h"

#include "meios/records/link.h"

#include "meios/detail/foreign_capture.h"

#include <pugixml.hpp>

#include <vector>
#include <optional>

namespace meios::detail
{

std::optional<link<double>> sdf_world_link(const std::vector<pugi::xml_node> &joints, const sdf_input &in)
{
    for(const pugi::xml_node &joint : joints)
    {
        const pugi::xml_node parent = joint.child("parent");
        if(element_text(parent) != sdf_world_name)
            continue;
        link<double> world{};
        world.name       = sdf_world_name;
        world.origin_loc = in.at(parent);
        return world;
    }
    return std::nullopt;
}

}
