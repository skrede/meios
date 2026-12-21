#ifndef HPP_GUARD_MEIOS_MODEL_RECORDS_ROBOT_INFO_H
#define HPP_GUARD_MEIOS_MODEL_RECORDS_ROBOT_INFO_H

#include <string>
#include <optional>

namespace meios
{

struct robot_info
{
    std::string name;
    std::optional<std::string> version;
};

}

#endif
