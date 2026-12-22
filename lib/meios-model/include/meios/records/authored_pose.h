#ifndef HPP_GUARD_MEIOS_MODEL_RECORDS_AUTHORED_POSE_H
#define HPP_GUARD_MEIOS_MODEL_RECORDS_AUTHORED_POSE_H

#include "meios/diagnostic/source_location.h"

#include "meios/math/vector3.h"
#include "meios/math/rotations.h"

#include <string>
#include <variant>

namespace meios
{

template <typename Scalar = double>
struct authored_pose
{
    // Empty where the format's default frame applies.
    std::string relative_to;
    vector3<Scalar> translation;
    std::variant<rpy<Scalar>, quaternion<Scalar>> rotation;
    // The unit of an rpy rotation: degrees when set, radians otherwise.
    bool degrees;
    source_location loc;
};

}

#endif
