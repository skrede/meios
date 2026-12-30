#include "writer_detail.h"

#include "meios/records/joint.h"
#include "meios/records/joint_extras.h"

#include "meios/xacro/detail/numeric.h"

#include "meios/diagnostic/diagnostic_code.h"

#include <pugixml.hpp>

#include <cmath>
#include <limits>
#include <string>
#include <optional>

namespace meios::detail
{

namespace
{

std::string kind_to_string(joint_kind kind)
{
    switch(kind)
    {
        case joint_kind::revolute:   return "revolute";
        case joint_kind::continuous: return "continuous";
        case joint_kind::prismatic:  return "prismatic";
        case joint_kind::floating:   return "floating";
        case joint_kind::planar:     return "planar";
        case joint_kind::fixed:      return "fixed";
        // The writer refuses a ball joint first; a direct caller gets a type a reader refuses, never another joint.
        case joint_kind::ball:       return "ball";
    }
    return "fixed";
}

bool needs_axis(joint_kind kind)
{
    return kind == joint_kind::revolute || kind == joint_kind::continuous
        || kind == joint_kind::prismatic || kind == joint_kind::planar;
}

// A NaN is not equal to 0, so it counts as a spring too.
bool has_spring(const dynamics<double> &dyn)
{
    return dyn.spring_stiffness != 0.0 || dyn.spring_reference != 0.0;
}

enum class limit_form
{
    whole,
    rates,
    absent
};

// URDF requires the effort and the velocity of a <limit>, and lets a continuous joint leave out the position bounds.
limit_form form_of(joint_kind kind, const joint_limits<double> &lim)
{
    constexpr double unbounded = std::numeric_limits<double>::infinity();
    if(kind != joint_kind::continuous || lim.lower != -unbounded || lim.upper != unbounded)
        return limit_form::whole;
    return lim.effort == unbounded && lim.velocity == unbounded ? limit_form::absent : limit_form::rates;
}

std::optional<std::string> unwritable_bound(joint_kind kind, const joint_limits<double> &lim)
{
    const limit_form form = form_of(kind, lim);
    if(form == limit_form::absent)
        return std::nullopt;
    if(form == limit_form::whole && !std::isfinite(lim.lower))
        return "lower";
    if(form == limit_form::whole && !std::isfinite(lim.upper))
        return "upper";
    if(!std::isfinite(lim.effort))
        return "effort";
    if(!std::isfinite(lim.velocity))
        return "velocity";
    return std::nullopt;
}

void append_limits(pugi::xml_node parent, joint_kind kind, const joint_limits<double> &lim)
{
    const limit_form form = form_of(kind, lim);
    if(form == limit_form::absent)
        return;
    pugi::xml_node node = parent.append_child("limit");
    if(form == limit_form::whole)
    {
        node.append_attribute("lower").set_value(print_double(lim.lower).c_str());
        node.append_attribute("upper").set_value(print_double(lim.upper).c_str());
    }
    node.append_attribute("effort").set_value(print_double(lim.effort).c_str());
    node.append_attribute("velocity").set_value(print_double(lim.velocity).c_str());
}

void append_mimic(pugi::xml_node parent, const mimic &couple)
{
    pugi::xml_node node = parent.append_child("mimic");
    set_record_text(node.append_attribute("joint"), couple.joint);
    node.append_attribute("multiplier").set_value(print_double(couple.multiplier).c_str());
    node.append_attribute("offset").set_value(print_double(couple.offset).c_str());
}

void append_dynamics(pugi::xml_node parent, const dynamics<double> &dyn)
{
    pugi::xml_node node = parent.append_child("dynamics");
    node.append_attribute("damping").set_value(print_double(dyn.damping).c_str());
    node.append_attribute("friction").set_value(print_double(dyn.friction).c_str());
}

void append_safety(pugi::xml_node parent, const safety_controller<double> &safety)
{
    pugi::xml_node node = parent.append_child("safety_controller");
    node.append_attribute("soft_lower_limit").set_value(print_double(safety.soft_lower_limit).c_str());
    node.append_attribute("soft_upper_limit").set_value(print_double(safety.soft_upper_limit).c_str());
    node.append_attribute("k_position").set_value(print_double(safety.k_position).c_str());
    node.append_attribute("k_velocity").set_value(print_double(safety.k_velocity).c_str());
}

void append_calibration(pugi::xml_node parent, const calibration<double> &calib)
{
    pugi::xml_node node = parent.append_child("calibration");
    if(calib.rising)
        node.append_attribute("rising").set_value(print_double(*calib.rising).c_str());
    if(calib.falling)
        node.append_attribute("falling").set_value(print_double(*calib.falling).c_str());
}

void append_extras(pugi::xml_node node, const joint<double> &edge)
{
    if(edge.limits)
        append_limits(node, edge.kind, *edge.limits);
    if(edge.couple)
        append_mimic(node, *edge.couple);
    if(edge.dyn)
        append_dynamics(node, *edge.dyn);
    if(edge.safety)
        append_safety(node, *edge.safety);
    if(edge.calib)
        append_calibration(node, *edge.calib);
}

}

std::optional<joint_refusal> joint_fault(const joint<double> &edge)
{
    const std::string owner = "joint '" + edge.name + "'";
    if(edge.closes_loop)
        return joint_refusal{diagnostic_code::unwritable_model, owner + " closes a loop, and URDF cannot hold one"};
    if(edge.kind == joint_kind::ball)
        return joint_refusal{diagnostic_code::unwritable_joint_kind, owner + " is a ball joint, and URDF has no ball joint"};
    if(edge.dyn && has_spring(*edge.dyn))
        return joint_refusal{diagnostic_code::unwritable_model, owner + " has a spring, and URDF has no spring"};
    const std::optional<std::string> bound = edge.limits ? unwritable_bound(edge.kind, *edge.limits) : std::nullopt;
    if(bound)
        return joint_refusal{diagnostic_code::unwritable_model, "the " + *bound + " limit of " + owner + " is not finite, and URDF has no infinite limit"};
    return std::nullopt;
}

void append_joint(pugi::xml_node parent, const joint<double> &edge)
{
    pugi::xml_node node = parent.append_child("joint");
    set_record_text(node.append_attribute("name"), edge.name);
    node.append_attribute("type").set_value(kind_to_string(edge.kind).c_str());
    set_record_text(node.append_child("parent").append_attribute("link"), edge.parent);
    set_record_text(node.append_child("child").append_attribute("link"), edge.child);
    append_origin(node, edge.origin);
    if(needs_axis(edge.kind))
        node.append_child("axis").append_attribute("xyz").set_value(xyz_string(edge.axis).c_str());
    append_extras(node, edge);
}

}
