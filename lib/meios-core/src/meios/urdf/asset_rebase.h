#ifndef HPP_GUARD_MEIOS_URDF_ASSET_REBASE_H
#define HPP_GUARD_MEIOS_URDF_ASSET_REBASE_H

#include "asset_place.h"

#include "meios/urdf/parse_context.h"

#include "meios/diagnostic/source_location.h"

#include <string>
#include <filesystem>

namespace meios::detail
{

// A relative reference and the file it resolved to.
struct answered_reference
{
    std::string uri;
    asset_place writing;
    std::filesystem::path file;
    // The file is a layer's scratch copy, so no text may hold its path.
    bool scratch;
};

// Whether a load of the top-level document would resolve the text to that very file. Logs nothing.
bool reaches(const std::string &text, const std::filesystem::path &file, const asset_place &top, const parse_context &ctx);

// The text under which the top-level document names the file: a path from its directory, a package:// reference or an
// absolute path; a file in an unpacked tree gets no path that names or climbs through its scratch directory. Each is used
// only where a reload reaches the file by it; where none does, a warning says so.
std::string rebased_text(const answered_reference &answered, const asset_place &top, parse_context &ctx, const source_location &loc);

// The text as written where it reaches the file from the top-level document too.
std::string text_from_top(const answered_reference &answered, const asset_place &top, parse_context &ctx, const source_location &loc);

}

#endif
