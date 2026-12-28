#include "walk.h"
#include "sdf_detail.h"

#include "meios/records/link.h"

#include <pugixml.hpp>

#include <optional>

namespace meios::detail
{

std::optional<link<double>> read_sdf_link(const sdf_link_nodes &nodes, const sdf_input &in)
{
    link<double> built{};
    built.name       = nodes.link.attribute("name").value();
    built.origin_loc = in.at(nodes.link);
    bool ok          = check_sdf_pose(nodes.link, in);
    if(nodes.kept.inertial)
    {
        built.body = read_sdf_inertial(nodes.kept.inertial, built.name, in);
        ok         = built.body.has_value() && ok;
    }
    for(pugi::xml_node shape : nodes.kept.visuals)
        ok = check_sdf_pose(shape, in) && ok;
    for(pugi::xml_node shape : nodes.kept.collisions)
        ok = check_sdf_pose(shape, in) && ok;
    if(!ok)
        return std::nullopt;
    return built;
}

}
