#ifndef HPP_GUARD_MEIOS_URDF_LOAD_SNIFF_H
#define HPP_GUARD_MEIOS_URDF_LOAD_SNIFF_H

#include "meios/diagnostic/load_error.h"

#include <utility>
#include <optional>
#include <filesystem>
#include <string_view>

namespace meios::detail
{

struct sniff_result
{
    sniff_result(std::optional<load_error> error_value, bool expandable_value)
            : error(std::move(error_value))
            , expandable(expandable_value)
    {
    }

    std::optional<load_error> error;
    bool expandable;
};

// Answers a parse failure or a non-<robot> root as a load_error rather than logging it: drive_load alone turns it into
// the load's error channel.
sniff_result sniff_robot(std::string_view bytes, const std::filesystem::path &path);

}

#endif
