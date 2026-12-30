#ifndef HPP_GUARD_MEIOS_UNIT_SDF_RENDERED_H
#define HPP_GUARD_MEIOS_UNIT_SDF_RENDERED_H

#include "sdf_tree.h"
#include "sdf_shown.h"
#include "sdf_fixture.h"

#include <string>
#include <vector>
#include <cstdint>
#include <variant>
#include <optional>

namespace
{

struct shape_text
{
    std::string operator()(const meios::mesh<double> &one) const
    {
        return "mesh " + shown(one.filename) + shown(one.scale) + shown(one.resolved_path);
    }
    std::string operator()(const meios::box<double> &one) const
    {
        return "box " + shown(one.size);
    }
    std::string operator()(const meios::cylinder<double> &one) const
    {
        return "cylinder " + shown(one.radius) + shown(one.length);
    }
    std::string operator()(const meios::sphere<double> &one) const
    {
        return "sphere " + shown(one.radius);
    }
};

inline std::string shown(const meios::rgba<double> &one)
{
    return shown(one.r) + shown(one.g) + shown(one.b) + shown(one.a);
}

inline std::string shown(const meios::material<double> &one)
{
    return "material " + shown(one.color);
}

inline std::string shown(const meios::ode_friction<double> &one)
{
    return "ode " + shown(one.mu) + shown(one.mu2) + shown(one.fdir1) + shown(one.slip1) + shown(one.slip2);
}

inline std::string shown(const meios::bullet_friction<double> &one)
{
    return "bullet " + shown(one.friction) + shown(one.friction2) + shown(one.fdir1) + shown(one.rolling_friction);
}

inline std::string shown(const meios::surface<double> &one)
{
    return "surface " + shown(one.ode) + shown(one.bullet);
}

inline std::string shown(const meios::inertial<double> &one)
{
    return "inertial " + shown(one.mass) + shown(one.tensor.ixx) + shown(one.tensor.ixy) + shown(one.tensor.ixz) + shown(one.tensor.iyy) + shown(one.tensor.iyz) + shown(one.tensor.izz);
}

inline std::string shown(const meios::frame<double> &one)
{
    return "frame " + shown(one.name) + std::to_string(static_cast<std::int32_t>(one.kind)) + " in " + shown(one.body) + shown(one.offset) + shown(one.authored) +
            spot(one.origin_loc.value_or(meios::source_location{}));
}

inline std::string shown(const meios::floating_root<double> &one)
{
    return "floating root " + shown(one.link) + shown(one.initial) + shown(one.authored) + spot(one.origin_loc.value_or(meios::source_location{}));
}

inline std::string shown(const meios::joint<double> &one)
{
    return "joint " + shown(one.name) + std::to_string(static_cast<std::int32_t>(one.kind)) + " from " + shown(one.parent) + "to " + shown(one.child) + shown(one.origin) +
            shown(one.axis) + shown(one.limits) + shown(one.dyn) + shown(one.couple) + shown(one.authored) + spot(one.origin_loc.value_or(meios::source_location{}));
}

inline std::string shown(const meios::captured_diagnostic &one)
{
    return std::string(meios::to_string(one.code)) + ' ' + spot(one.loc) + ' ' + one.message;
}

// The origin of a visual, a collision or an inertial, and the pose it was written as.
template<typename Part>
std::string stood(const Part &one)
{
    return "origin " + shown(one.origin) + shown(one.authored);
}

template<typename Node>
std::string spots(const Node &node)
{
    std::string out = spot(node.loc);
    for(const meios::extension_attribute &attr : node.attributes)
        out += ' ' + spot(attr.loc);
    for(const meios::extension_node &child : node.children)
        out += " (" + spots(child) + ')';
    return out;
}

inline std::vector<std::string> rendered(const sdf_reading &out)
{
    std::vector<std::string> all = out.sink.calls;
    for(const meios::link<double> &link : out.sink.links)
    {
        all.push_back(link.name + ' ' + spot(link.origin_loc.value_or(meios::source_location{})) + ' ' + shown(link.authored) + shown(link.body) + (link.body ? stood(*link.body) : ""));
        for(const meios::visual<double> &one : link.visuals)
            all.push_back("visual " + std::visit(shape_text{}, one.geom.shape) + shown(one.material_inline) + stood(one));
        for(const meios::collision<double> &one : link.collisions)
            all.push_back("collision " + std::visit(shape_text{}, one.geom.shape) + shown(one.surf) + stood(one));
    }
    for(const meios::joint<double> &one : out.sink.joints)
        all.push_back(shown(one));
    for(const meios::frame<double> &one : out.sink.frames)
        all.push_back(shown(one));
    for(const meios::floating_root<double> &one : out.sink.floating_roots)
        all.push_back(shown(one));
    for(const std::string &one : placed(out))
        all.push_back(one);
    for(const meios::extension &one : out.sink.extensions)
        all.push_back(written(one) + " at " + spots(one));
    for(const meios::captured_diagnostic &one : out.records)
        all.push_back(shown(one));
    all.push_back("errors " + std::to_string(out.errors) + ", claims " + std::to_string(static_cast<std::int32_t>(out.claims)));
    return all;
}

}

#endif
