#ifndef HPP_GUARD_MEIOS_MODEL_RECORDS_SURFACE_H
#define HPP_GUARD_MEIOS_MODEL_RECORDS_SURFACE_H

#include "meios/math/vector3.h"

#include <optional>

namespace meios
{

template <typename Scalar = double>
struct ode_friction
{
    std::optional<Scalar> mu;
    std::optional<Scalar> mu2;
    std::optional<vector3<Scalar>> fdir1;
    std::optional<Scalar> slip1;
    std::optional<Scalar> slip2;
};

template <typename Scalar = double>
struct bullet_friction
{
    std::optional<Scalar> friction;
    std::optional<Scalar> friction2;
    std::optional<vector3<Scalar>> fdir1;
    std::optional<Scalar> rolling_friction;
};

// The blocks of other engines are carried in the extension tree.
template <typename Scalar = double>
struct surface
{
    std::optional<ode_friction<Scalar>> ode;
    std::optional<bullet_friction<Scalar>> bullet;
};

}

#endif
