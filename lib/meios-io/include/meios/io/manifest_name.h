#ifndef HPP_GUARD_MEIOS_IO_MANIFEST_NAME_H
#define HPP_GUARD_MEIOS_IO_MANIFEST_NAME_H

#include "meios/expected.h"

#include <string>
#include <string_view>

namespace meios::detail
{

enum class manifest_fault
{
    unparsed,
    nameless,
};

// The name a ROS package.xml gives its package, without the white space around it.
expected<std::string, manifest_fault> manifest_name(std::string_view bytes);

}

#endif
