#ifndef HPP_GUARD_MEIOS_XACRO_INCLUDE_OPTIONS_H
#define HPP_GUARD_MEIOS_XACRO_INCLUDE_OPTIONS_H

#include <filesystem>

namespace meios
{

struct include_options
{
    include_options()
        : unnamed_document_directory()
    {
    }

    // Where a document expanded under no name reads beside; while empty, it reads beside nothing.
    std::filesystem::path unnamed_document_directory;
};

}

#endif
