#ifndef HPP_GUARD_MEIOS_XACRO_INCLUDE_OPTIONS_H
#define HPP_GUARD_MEIOS_XACRO_INCLUDE_OPTIONS_H

#include <filesystem>

namespace meios
{

// Setting climb_above_document or follow_outside_links lets a description name any file the process can open, save
// that a climb in a document a layer serves without a path stays in its package; only the caller sets them.
struct include_options
{
    include_options()
        : climb_above_document(false)
        , follow_outside_links(false)
        , unnamed_document_directory()
    {
    }

    bool climb_above_document;
    // Admits a link out of the document's directories, a package root, the find's directory or a layer-admitted
    // directory, the spelling judged as the platform walks it; a followed link's answer is final.
    bool follow_outside_links;
    // Where a document expanded under no name reads beside; while empty, it reads beside nothing.
    std::filesystem::path unnamed_document_directory;
};

}

#endif
