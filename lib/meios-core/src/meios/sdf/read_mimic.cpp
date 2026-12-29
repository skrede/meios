#include "walk.h"
#include "classify.h"
#include "read_joint.h"
#include "read_mimic.h"

#include "meios/urdf/urdf_detail.h"

#include "meios/records/joint_extras.h"

#include "meios/xacro/xml_name.h"

#include "meios/diagnostic/diagnostic_code.h"

#include <pugixml.hpp>

#include <map>
#include <span>
#include <cmath>
#include <string>
#include <vector>
#include <utility>
#include <optional>
#include <string_view>

namespace meios::detail
{

namespace
{

using joint_names = std::map<std::string_view, pugi::xml_node>;

bool check_axis(pugi::xml_node node, const sdf_input &in)
{
    const pugi::xml_attribute written = node.attribute("axis");
    const std::string axis(trim_xml_space(written.value()));
    bool ok = true;
    if(!axis.empty() && axis != "axis")
        refuse_sdf_attribute(node, written, diagnostic_code::unsupported_construct, "a joint that is read has no axis '" + axis + "' to follow, only its 'axis'", in, ok);
    return ok;
}

// The formula of mimic.sdf is multiplier * (leader - reference) + offset, and the record has no reference. Rounds once, the
// same on every platform.
double folded_offset(double multiplier, double offset, double reference)
{
    return reference == 0.0 ? offset : std::fma(-multiplier, reference, offset);
}

// Empty where the leader is a joint that moves.
std::string fault_of(pugi::xml_node joint, const std::string &leader, const joint_names &named)
{
    const auto found = named.find(leader);
    if(found == named.end())
        return "the model has no joint '" + leader + "' for " + sdf_named(joint) + " to follow";
    if(found->second == joint)
        return sdf_named(joint) + " cannot follow itself";
    return sdf_uses_axis(found->second) ? std::string() : sdf_named(joint) + " cannot follow " + sdf_named(found->second) + ", which has no axis";
}

bool check_leader(pugi::xml_node joint, pugi::xml_node node, const joint_names &named, const sdf_input &in)
{
    const pugi::xml_attribute written = node.attribute("joint");
    const std::string leader(trim_xml_space(written.value()));
    const std::string fault = leader.empty() ? leader : fault_of(joint, leader, named);
    bool ok                 = true;
    if(leader.empty())
        report_structural(in.ctx, in.at(node), diagnostic_code::dangling_mimic, "the <mimic> of " + sdf_named(joint) + " names no joint to follow", ok);
    else if(!fault.empty())
        refuse_sdf_attribute(node, written, diagnostic_code::dangling_mimic, fault, in, ok);
    return ok;
}

}

bool read_sdf_mimic(pugi::xml_node axis, std::optional<mimic> &out, const sdf_input &in)
{
    const pugi::xml_node node = axis.child("mimic");
    if(!node)
        return true;
    mimic built{std::string(trim_xml_space(node.attribute("joint").value())), 1.0, 0.0};
    double reference = 0.0;
    bool ok          = check_axis(node, in);
    ok               = read_sdf_value(node, "multiplier", std::span(&built.multiplier, 1), in) != sdf_outcome::refused && ok;
    ok               = read_sdf_value(node, "offset", std::span(&built.offset, 1), in) != sdf_outcome::refused && ok;
    ok               = read_sdf_value(node, "reference", std::span(&reference, 1), in) != sdf_outcome::refused && ok;
    if(!ok)
        return false;
    built.offset = folded_offset(built.multiplier, built.offset, reference);
    if(!std::isfinite(built.offset))
        report_structural(in.ctx, in.at(node), diagnostic_code::invalid_number,
                          "the offset of the <mimic> of " + sdf_named(axis.parent()) + " is too large for a number once the reference is folded into it", ok);
    out = std::move(built);
    return ok;
}

bool check_sdf_mimics(const std::vector<pugi::xml_node> &joints, const sdf_input &in)
{
    joint_names named;
    for(const pugi::xml_node &one : joints)
        named.emplace(one.attribute("name").value(), one);
    bool ok = true;
    for(const pugi::xml_node &one : joints)
        // Nothing in a joint without a type is judged.
        if(const pugi::xml_node node = one.child("axis").child("mimic"); node && sdf_uses_axis(one) && sdf_joint_kind(one))
            ok = check_leader(one, node, named, in) && ok;
    return ok;
}

}
