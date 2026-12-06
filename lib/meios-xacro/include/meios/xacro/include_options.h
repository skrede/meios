#ifndef HPP_GUARD_MEIOS_XACRO_INCLUDE_OPTIONS_H
#define HPP_GUARD_MEIOS_XACRO_INCLUDE_OPTIONS_H

#include "meios/xacro/link_policy.h"

#include <filesystem>

namespace meios
{

// Setting climb_above_document, or outside_links to any, lets a description name any file the process can open, save
// that a climb in a document a layer serves without a path stays in its package; only the caller sets them.
struct include_options
{
    include_options()
        : climb_above_document(false)
        , outside_links(link_policy::contained)
        , unnamed_document_directory()
    {
    }

    bool climb_above_document;
    link_policy outside_links;
    // Where a document expanded under no name reads beside; while empty, it reads beside nothing.
    std::filesystem::path unnamed_document_directory;
};

}

#endif
