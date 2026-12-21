#ifndef HPP_GUARD_MEIOS_MODEL_RECORDS_LOOP_CONSTRAINT_H
#define HPP_GUARD_MEIOS_MODEL_RECORDS_LOOP_CONSTRAINT_H

#include "meios/math/vector3.h"
#include "meios/math/transform.h"

#include <string>

namespace meios
{

enum class loop_kind
{
    fixed,
    hinge,
    slider,
    ball
};

// The axis is in the closing joint's frame; each offset places the constraint frame relative to its own link.
template <typename Scalar = double>
struct loop_constraint
{
    std::string parent;
    std::string child;
    std::string joint;
    loop_kind kind;
    vector3<Scalar> axis;
    transform<Scalar> parent_offset;
    transform<Scalar> child_offset;
};

}

#endif
