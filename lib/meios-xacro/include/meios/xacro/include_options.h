#ifndef HPP_GUARD_MEIOS_XACRO_INCLUDE_OPTIONS_H
#define HPP_GUARD_MEIOS_XACRO_INCLUDE_OPTIONS_H

#include <filesystem>

namespace meios
{

// climb_above_document lifts a relative include's boundary. follow_outside_links lifts the one an include,
// an auxiliary document and an asset beside its document keep, and the one an absolute or find-led include,
// auxiliary document and mesh, and a mesh a package root leads, keep where the spelling lies inside the
// document's directories, a package root, the find's directory or a directory a source layer admits, the
// spelling judged as the platform walks it: where the platform takes a parent step after a link at the link's
// target, so does the judgment, which then admits only beneath that target's parent. A followed link's answer is final.
// Each reads where the operating system resolves, so a description can name any file the process can open,
// except that a climb in a document a layer serves without a path stays in its package; only the caller sets them.
// unnamed_document_directory is where a document expanded under no name reads beside, and it reads beside
// nothing while it is empty.
struct include_options
{
    include_options()
        : climb_above_document(false)
        , follow_outside_links(false)
        , unnamed_document_directory()
    {
    }

    bool climb_above_document;
    bool follow_outside_links;
    std::filesystem::path unnamed_document_directory;
};

}

#endif
