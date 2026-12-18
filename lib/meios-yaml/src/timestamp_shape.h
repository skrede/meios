#ifndef HPP_GUARD_MEIOS_YAML_TIMESTAMP_SHAPE_H
#define HPP_GUARD_MEIOS_YAML_TIMESTAMP_SHAPE_H

#include "meios/xacro/detail/timestamp.h"

#include <optional>
#include <string_view>

namespace meios::detail
{

// A scalar of the timestamp shape whose calendar holds no such date or time carries no stamp.
struct timestamp_parse
{
    std::optional<timestamp> stamp;
};

std::optional<timestamp_parse> timestamp_shape(std::string_view text);

}

#endif
