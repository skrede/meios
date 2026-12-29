#include "walk.h"
#include "read_axis.h"
#include "read_mimic.h"
#include "rigid_pose.h"

#include "meios/urdf/urdf_detail.h"

#include "meios/records/joint.h"
#include "meios/records/joint_extras.h"

#include "meios/math/vector3.h"

#include "meios/diagnostic/diagnostic_code.h"

#include <pugixml.hpp>

#include <span>
#include <string>
#include <optional>

namespace meios::detail
{

namespace
{

struct term
{
    const char *name;
    double dynamics<double>::*member;
};

constexpr term terms[] = {
        {"damping", &dynamics<double>::damping},
        {"friction", &dynamics<double>::friction},
        {"spring_stiffness", &dynamics<double>::spring_stiffness},
        {"spring_reference", &dynamics<double>::spring_reference},
};

bool read_direction(pugi::xml_node node, vector3<double> &out, const sdf_input &in)
{
    const pugi::xml_node axis = node.child("axis");
    const auto refuse         = [&](pugi::xml_node at, diagnostic_code code, const std::string &fault)
    {
        bool ok = true;
        report_structural(in.ctx, in.at(at), code, sdf_named(node) + " moves about or along an axis, and " + fault, ok);
        return ok;
    };
    double v[3]               = {0.0, 0.0, 0.0};
    const sdf_outcome outcome = read_sdf_value(axis, "xyz", v, in);
    if(outcome == sdf_outcome::refused)
        return false;
    if(outcome == sdf_outcome::absent)
        return refuse(axis ? axis : node, diagnostic_code::missing_axis, axis ? "its <axis> has no direction in an <xyz>" : "declares no <axis>");
    if(v[0] == 0.0 && v[1] == 0.0 && v[2] == 0.0)
        return refuse(axis.child("xyz"), diagnostic_code::zero_axis, "an <xyz> of zeros is no direction");
    out = sdf_unit_vector({v[0], v[1], v[2]});
    return true;
}

bool read_dynamics(pugi::xml_node node, std::optional<dynamics<double>> &out, const sdf_input &in)
{
    if(!node)
        return true;
    dynamics<double> built{};
    bool ok = true;
    for(const term &one : terms)
        ok = read_sdf_value(node, one.name, std::span(&(built.*one.member), 1), in) != sdf_outcome::refused && ok;
    out = built;
    return ok;
}

}

bool read_sdf_axis(pugi::xml_node node, joint<double> &out, const sdf_input &in)
{
    const pugi::xml_node axis = node.child("axis");
    bool ok                   = read_direction(node, out.axis, in);
    ok                        = read_sdf_limits(axis, out.limits.emplace(), in) && ok;
    ok                        = read_dynamics(axis.child("dynamics"), out.dyn, in) && ok;
    return read_sdf_mimic(axis, out.couple, in) && ok;
}

}
