#ifndef HPP_GUARD_MEIOS_URDF_ASSET_URI_H
#define HPP_GUARD_MEIOS_URDF_ASSET_URI_H

#include "meios/urdf/parse_context.h"

#include "meios/io/containment.h"

#include "meios/detail/writing_file.h"

#include "meios/diagnostic/source_location.h"

#include <string>
#include <optional>
#include <filesystem>
#include <string_view>

namespace meios::detail
{

enum class asset_uri_form
{
    package,
    relative,
    absolute,
    foreign_scheme,
};

std::optional<std::string_view> scheme_of(std::string_view uri);

std::string_view after_scheme(std::string_view uri);

asset_uri_form classify_asset_uri(std::string_view uri);

// Empty for the authority-less spelling and for the lenient drive spelling, which is a path rather than a host.
std::string_view file_authority(std::string_view uri);

// Strips the scheme and percent-decodes, so a file:// URI then travels the code path a bare absolute path does.
std::string file_uri_to_path(std::string_view uri);

// Admits the given document's directories in front of the top-level document's, the package roots and the layers.
contained_read_result first_container(const std::filesystem::path &candidate, const std::filesystem::path &document, const parse_context &ctx);

// A path no admitted root contains is unreachable, and one contained but not a regular file is absent; only the
// latter is the missing-asset policy's.
std::optional<std::string> resolve_contained(const std::filesystem::path &candidate, parse_context &ctx, const source_location &loc, const std::string &uri);

std::optional<std::string> resolve_package(const std::string &uri, parse_context &ctx, const source_location &loc);

// The resolved file, absent only once a diagnostic has said why, and the text that names it from the top-level document:
// the one written, but for a relative reference answered beside an included file. An unresolved one keeps its text.
struct resolved_reference
{
    std::optional<std::string> path;
    std::string text;
};

resolved_reference resolve_relative(const std::string &uri, const writing_file &writer, parse_context &ctx, const source_location &loc);

// No form a description can author leaves without a path or a diagnostic.
resolved_reference resolve_reference(const std::string &uri, const writing_file &writer, parse_context &ctx, const source_location &loc);

// The file `load_urdf` was asked for, with the layer that served it where one did.
writing_file top_level_file(const parse_context &ctx);

// For a reference no element carries, which counts as written in the top-level document.
std::optional<std::string> resolve_asset_uri(const std::string &uri, parse_context &ctx, const source_location &loc);

}

#endif
