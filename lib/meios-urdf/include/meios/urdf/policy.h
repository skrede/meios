#ifndef HPP_GUARD_MEIOS_URDF_POLICY_H
#define HPP_GUARD_MEIOS_URDF_POLICY_H

#include "meios/diagnostic/strictness.h"

namespace meios
{

enum class material_policy
{
    fail,
    warn,
    skip,
};

}

#endif
