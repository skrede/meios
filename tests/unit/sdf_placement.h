#ifndef HPP_GUARD_MEIOS_UNIT_SDF_PLACEMENT_H
#define HPP_GUARD_MEIOS_UNIT_SDF_PLACEMENT_H

#include "rotation_matrix.h"

#include <meios/math/vector3.h>
#include <meios/math/transform.h>

#include <catch2/catch_test_macros.hpp>

#include <cmath>

namespace
{

// Allows for a few units of rounding at distances of about one, and compares rotations, not angles.
inline void check_at(const meios::transform<double> &at, const meios::vector3<double> &shift, const matrix &turn)
{
    CHECK(std::abs(at.translation.x - shift.x) < 1e-14);
    CHECK(std::abs(at.translation.y - shift.y) < 1e-14);
    CHECK(std::abs(at.translation.z - shift.z) < 1e-14);
    CHECK(angle_between(turned_by(at.rotation), turn) < 1e-14);
}

// Without any rounding.
inline void check_identity(const meios::transform<double> &at)
{
    CHECK((at.translation.x == 0.0 && at.translation.y == 0.0 && at.translation.z == 0.0));
    CHECK((at.rotation.roll == 0.0 && at.rotation.pitch == 0.0 && at.rotation.yaw == 0.0));
}

}

#endif
