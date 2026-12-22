#ifndef HPP_GUARD_MEIOS_MODEL_RECORDS_FRAME_H
#define HPP_GUARD_MEIOS_MODEL_RECORDS_FRAME_H

#include "meios/records/authored_pose.h"

#include "meios/diagnostic/source_location.h"

#include "meios/math/transform.h"

#include <string>
#include <optional>

namespace meios
{

enum class frame_kind
{
    model,
    link,
    joint,
    explicit_frame
};

template <typename Scalar = double>
struct frame
{
    std::string name;
    frame_kind kind;
    std::string body;
    // Places the frame relative to the meios frame of body; the identity where the two coincide.
    transform<Scalar> offset;
    std::optional<authored_pose<Scalar>> authored;
    std::optional<source_location> origin_loc;
};

}

#endif
