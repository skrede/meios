#ifndef HPP_GUARD_MEIOS_MODEL_RECORDS_FLOATING_ROOT_H
#define HPP_GUARD_MEIOS_MODEL_RECORDS_FLOATING_ROOT_H

#include "meios/records/authored_pose.h"

#include "meios/diagnostic/source_location.h"

#include "meios/math/transform.h"

#include <string>
#include <optional>

namespace meios
{

// The link itself still arrives through on_link; this record adds only its initial placement.
template <typename Scalar = double>
struct floating_root
{
    std::string link;
    transform<Scalar> initial;
    std::optional<authored_pose<Scalar>> authored;
    std::optional<source_location> origin_loc;
};

}

#endif
