#include "rigid_pose.h"
#include "sdf_detail.h"

#include "meios/urdf/urdf_detail.h"

#include "meios/records/inertial.h"

#include "meios/math/inertia.h"

#include "meios/diagnostic/diagnostic_code.h"

#include <pugixml.hpp>

#include <span>
#include <string>
#include <optional>
#include <string_view>

namespace meios::detail
{

namespace
{

struct inertial_input
{
    pugi::xml_node node;
    const std::string &link_name;
    const sdf_input &in;
};

struct tensor_component
{
    const char *name;
    double inertia<double>::*member;
};

constexpr tensor_component components[] = {
        {"ixx", &inertia<double>::ixx}, {"ixy", &inertia<double>::ixy}, {"ixz", &inertia<double>::ixz},
        {"iyy", &inertia<double>::iyy}, {"iyz", &inertia<double>::iyz}, {"izz", &inertia<double>::izz},
};

bool refuse_inertial(const inertial_input &from, diagnostic_code code, std::string_view fault)
{
    bool ok = true;
    report_structural(from.in.ctx, from.in.at(from.node), code, "<inertial> of <link name='" + from.link_name + "'> " + std::string(fault) + ", so the document is refused", ok);
    return ok;
}

bool read_mass(const inertial_input &from, double &out)
{
    const sdf_outcome outcome = read_sdf_value(from.node, "mass", std::span(&out, 1), from.in);
    if(outcome == sdf_outcome::absent)
        return refuse_inertial(from, diagnostic_code::missing_required_field, "declares no <mass>");
    return outcome == sdf_outcome::read;
}

bool read_tensor(const inertial_input &from, inertia<double> &out)
{
    const pugi::xml_node source = from.node.child("inertia");
    if(!source)
        return refuse_inertial(from, diagnostic_code::missing_required_field, "declares no <inertia>");
    bool ok = true;
    for(const tensor_component &one : components)
        ok = require_sdf_value(source, one.name, std::span(&(out.*one.member), 1), from.in) && ok;
    return ok;
}

}

std::optional<inertial<double>> read_sdf_inertial(pugi::xml_node node, const std::string &link_name, const sdf_input &in)
{
    const inertial_input from{node, link_name, in};
    inertial<double> out{};
    bool ok = read_sdf_pose(node, out.authored, in);
    ok      = read_mass(from, out.mass) && ok;
    ok      = read_tensor(from, out.tensor) && ok;
    if(!ok)
        return std::nullopt;
    if(const std::optional<inertia_violation> fault = inertia_fault(out))
    {
        refuse_inertial(from, fault->code, fault->what);
        return std::nullopt;
    }
    if(out.authored)
        out.origin = sdf_as_written(*out.authored);
    return out;
}

}
