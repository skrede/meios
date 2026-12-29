#ifndef HPP_GUARD_MEIOS_UNIT_RECORD_LEAF_PARTS_H
#define HPP_GUARD_MEIOS_UNIT_RECORD_LEAF_PARTS_H

#include "record_leaf_values.h"

#include <meios/math/inertia.h>
#include <meios/math/vector3.h>
#include <meios/math/rotations.h>
#include <meios/math/transform.h>

#include <meios/records/surface.h>
#include <meios/records/material.h>
#include <meios/records/joint_extras.h>
#include <meios/records/authored_pose.h>

#include <string>

namespace record_leaves
{

inline void add(leaves &out, const std::string &at, const meios::vector3<> &item)
{
    const auto &[x, y, z] = item;
    fields(out, at, {"x", "y", "z"}, x, y, z);
}

inline void add(leaves &out, const std::string &at, const meios::rpy<> &item)
{
    const auto &[roll, pitch, yaw] = item;
    fields(out, at, {"roll", "pitch", "yaw"}, roll, pitch, yaw);
}

inline void add(leaves &out, const std::string &at, const meios::quaternion<> &item)
{
    const auto &[w, x, y, z] = item;
    fields(out, at, {"w", "x", "y", "z"}, w, x, y, z);
}

inline void add(leaves &out, const std::string &at, const meios::axis_angle<> &item)
{
    const auto &[axis, angle] = item;
    fields(out, at, {"axis", "angle"}, axis, angle);
}

inline void add(leaves &out, const std::string &at, const meios::transform<> &item)
{
    const auto &[translation, rotation] = item;
    fields(out, at, {"translation", "rotation"}, translation, rotation);
}

inline void add(leaves &out, const std::string &at, const meios::inertia<> &item)
{
    const auto &[ixx, ixy, ixz, iyy, iyz, izz] = item;
    fields(out, at, {"ixx", "ixy", "ixz", "iyy", "iyz", "izz"}, ixx, ixy, ixz, iyy, iyz, izz);
}

inline void add(leaves &out, const std::string &at, const meios::authored_pose<> &item)
{
    const auto &[relative_to, translation, rotation, degrees, loc] = item;
    fields(out, at, {"relative_to", "translation", "rotation", "degrees", "loc"}, relative_to, translation, rotation, degrees, loc);
}

inline void add(leaves &out, const std::string &at, const meios::ode_friction<> &item)
{
    const auto &[mu, mu2, fdir1, slip1, slip2] = item;
    fields(out, at, {"mu", "mu2", "fdir1", "slip1", "slip2"}, mu, mu2, fdir1, slip1, slip2);
}

inline void add(leaves &out, const std::string &at, const meios::bullet_friction<> &item)
{
    const auto &[friction, friction2, fdir1, rolling_friction] = item;
    fields(out, at, {"friction", "friction2", "fdir1", "rolling_friction"}, friction, friction2, fdir1, rolling_friction);
}

inline void add(leaves &out, const std::string &at, const meios::surface<> &item)
{
    const auto &[ode, bullet] = item;
    fields(out, at, {"ode", "bullet"}, ode, bullet);
}

inline void add(leaves &out, const std::string &at, const meios::rgba<> &item)
{
    const auto &[r, g, b, a] = item;
    fields(out, at, {"r", "g", "b", "a"}, r, g, b, a);
}

inline void add(leaves &out, const std::string &at, const meios::joint_limits<> &item)
{
    const auto &[lower, upper, effort, velocity, lower_defaulted, upper_defaulted, effort_defaulted, velocity_defaulted] = item;
    fields(out, at, {"lower", "upper", "effort", "velocity", "lower_defaulted", "upper_defaulted", "effort_defaulted", "velocity_defaulted"}, lower, upper, effort, velocity,
           lower_defaulted, upper_defaulted, effort_defaulted, velocity_defaulted);
}

inline void add(leaves &out, const std::string &at, const meios::mimic &item)
{
    const auto &[joint, multiplier, offset] = item;
    fields(out, at, {"joint", "multiplier", "offset"}, joint, multiplier, offset);
}

inline void add(leaves &out, const std::string &at, const meios::dynamics<> &item)
{
    const auto &[damping, friction, spring_stiffness, spring_reference] = item;
    fields(out, at, {"damping", "friction", "spring_stiffness", "spring_reference"}, damping, friction, spring_stiffness, spring_reference);
}

inline void add(leaves &out, const std::string &at, const meios::safety_controller<> &item)
{
    const auto &[soft_lower_limit, soft_upper_limit, k_position, k_velocity] = item;
    fields(out, at, {"soft_lower_limit", "soft_upper_limit", "k_position", "k_velocity"}, soft_lower_limit, soft_upper_limit, k_position, k_velocity);
}

inline void add(leaves &out, const std::string &at, const meios::calibration<> &item)
{
    const auto &[rising, falling] = item;
    fields(out, at, {"rising", "falling"}, rising, falling);
}

}

#endif
