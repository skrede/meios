#ifndef HPP_GUARD_MEIOS_MODEL_RECORDS_INERTIAL_H
#define HPP_GUARD_MEIOS_MODEL_RECORDS_INERTIAL_H

#include "meios/records/authored_pose.h"

#include "meios/math/inertia.h"
#include "meios/math/transform.h"

#include <optional>

namespace meios
{

template <typename Scalar = double>
struct inertial
{
    transform<Scalar> origin;
    Scalar mass;
    inertia<Scalar> tensor;
    std::optional<authored_pose<Scalar>> authored;
};

}

#endif
