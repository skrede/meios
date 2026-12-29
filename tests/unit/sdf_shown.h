#ifndef HPP_GUARD_MEIOS_UNIT_SDF_SHOWN_H
#define HPP_GUARD_MEIOS_UNIT_SDF_SHOWN_H

#include "sdf_tree.h"

#include <meios/model.h>

#include <string>
#include <variant>
#include <optional>

namespace
{

inline std::string shown(double number)
{
    return std::to_string(number) + ' ';
}

inline std::string shown(const std::string &text)
{
    return text + ' ';
}

inline std::string shown(const meios::vector3<double> &v)
{
    return shown(v.x) + shown(v.y) + shown(v.z);
}

// Declared here, as the overload for an optional finds none that comes after it.
std::string shown(const meios::mimic &one);
std::string shown(const meios::rgba<double> &one);
std::string shown(const meios::surface<double> &one);
std::string shown(const meios::inertial<double> &one);
std::string shown(const meios::material<double> &one);
std::string shown(const meios::dynamics<double> &one);
std::string shown(const meios::ode_friction<double> &one);
std::string shown(const meios::joint_limits<double> &one);
std::string shown(const meios::authored_pose<double> &one);
std::string shown(const meios::bullet_friction<double> &one);

template<typename T>
std::string shown(const std::optional<T> &value)
{
    return value ? shown(*value) : "- ";
}

struct rotation_text
{
    std::string operator()(const meios::rpy<double> &one) const
    {
        return "rpy " + shown(one.roll) + shown(one.pitch) + shown(one.yaw);
    }
    std::string operator()(const meios::quaternion<double> &one) const
    {
        return "quaternion " + shown(one.w) + shown(one.x) + shown(one.y) + shown(one.z);
    }
};

inline std::string shown(const meios::authored_pose<double> &one)
{
    return "authored " + shown(one.relative_to) + shown(one.translation) + std::visit(rotation_text{}, one.rotation) + (one.degrees ? "degrees " : "radians ") + spot(one.loc) + ' ';
}

inline std::string shown(const meios::transform<double> &one)
{
    return shown(one.translation) + rotation_text{}(one.rotation);
}

inline std::string shown(const meios::joint_limits<double> &one)
{
    const auto bound = [](double value, bool defaulted) { return shown(value) + (defaulted ? "defaulted " : "written "); };
    return "limits " + bound(one.lower, one.lower_defaulted) + bound(one.upper, one.upper_defaulted) + bound(one.effort, one.effort_defaulted) +
            bound(one.velocity, one.velocity_defaulted);
}

inline std::string shown(const meios::dynamics<double> &one)
{
    return "dynamics " + shown(one.damping) + shown(one.friction) + shown(one.spring_stiffness) + shown(one.spring_reference);
}

inline std::string shown(const meios::mimic &one)
{
    return "mimic " + shown(one.joint) + shown(one.multiplier) + shown(one.offset);
}

}

#endif
