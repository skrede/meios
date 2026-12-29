#include "walk.h"
#include "rigid_pose.h"
#include "sdf_detail.h"

#include "meios/records/link.h"
#include "meios/records/visual.h"
#include "meios/records/geometry.h"
#include "meios/records/collision.h"

#include <pugixml.hpp>

#include <vector>
#include <utility>
#include <optional>

namespace meios::detail
{

namespace
{

// Goes on after a fault, so that every one of the link is reported.
template<typename Part>
bool read_parts(const std::vector<pugi::xml_node> &nodes, std::optional<Part> (*read)(pugi::xml_node, const sdf_input &), const sdf_input &in, std::vector<Part> &out)
{
    bool ok = true;
    for(pugi::xml_node node : nodes)
    {
        std::optional<Part> part = read(node, in);
        ok                       = part.has_value() && ok;
        if(part)
            out.push_back(std::move(*part));
    }
    return ok;
}

}

std::optional<visual<double>> read_sdf_visual(pugi::xml_node node, const sdf_input &in)
{
    visual<double> out{};
    bool ok                               = read_sdf_pose(node, out.authored, in);
    std::optional<geometry<double>> shape = read_sdf_geometry(node, in);
    ok                                    = read_sdf_material(node, out.material_inline, in) && ok;
    if(!ok || !shape)
        return std::nullopt;
    if(out.authored)
        out.origin = sdf_as_written(*out.authored);
    out.geom = std::move(*shape);
    return out;
}

std::optional<collision<double>> read_sdf_collision(pugi::xml_node node, const sdf_input &in)
{
    collision<double> out{};
    bool ok                               = read_sdf_pose(node, out.authored, in);
    std::optional<geometry<double>> shape = read_sdf_geometry(node, in);
    ok                                    = read_sdf_surface(node, out.surf, in) && ok;
    if(!ok || !shape)
        return std::nullopt;
    if(out.authored)
        out.origin = sdf_as_written(*out.authored);
    out.geom = std::move(*shape);
    return out;
}

std::optional<link<double>> read_sdf_link(const sdf_link_nodes &nodes, const sdf_input &in)
{
    link<double> built{};
    built.name       = nodes.link.attribute("name").value();
    built.origin_loc = in.at(nodes.link);
    bool ok          = read_sdf_pose(nodes.link, built.authored, in);
    if(nodes.kept.inertial)
    {
        built.body = read_sdf_inertial(nodes.kept.inertial, built.name, in);
        ok         = built.body.has_value() && ok;
    }
    ok = read_parts(nodes.kept.visuals, read_sdf_visual, in, built.visuals) && ok;
    ok = read_parts(nodes.kept.collisions, read_sdf_collision, in, built.collisions) && ok;
    if(!ok)
        return std::nullopt;
    return built;
}

}
