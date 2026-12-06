#ifndef HPP_GUARD_MEIOS_XACRO_INCLUDE_OPTIONS_H
#define HPP_GUARD_MEIOS_XACRO_INCLUDE_OPTIONS_H

#include "meios/xacro/link_policy.h"

#include <filesystem>

namespace meios
{

struct include_options
{
    include_options()
        : outside_links(link_policy::contained)
        , unnamed_document_directory()
    {
    }

    link_policy outside_links;
    // Where a document expanded under no name reads beside; while empty, it reads beside nothing.
    std::filesystem::path unnamed_document_directory;
};

}

#endif
