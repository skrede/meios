#ifndef HPP_GUARD_MEIOS_MODEL_RECORDS_COLLISION_H
#define HPP_GUARD_MEIOS_MODEL_RECORDS_COLLISION_H

#include "meios/records/surface.h"
#include "meios/records/geometry.h"
#include "meios/records/authored_pose.h"

#include "meios/math/transform.h"

#include <optional>

namespace meios
{

template <typename Scalar = double>
struct collision
{
    transform<Scalar> origin;
    geometry<Scalar> geom;
    std::optional<authored_pose<Scalar>> authored;
    std::optional<surface<Scalar>> surf;
};

}

#endif
