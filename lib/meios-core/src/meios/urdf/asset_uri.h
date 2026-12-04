#ifndef HPP_GUARD_MEIOS_URDF_ASSET_URI_H
#define HPP_GUARD_MEIOS_URDF_ASSET_URI_H

#include "meios/urdf/parse_context.h"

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

asset_uri_form classify_asset_uri(std::string_view uri);

// Empty for the authority-less spelling and for the lenient drive spelling, which is a path rather than a host.
std::string_view file_authority(std::string_view uri);

// Strips the scheme and percent-decodes, so a file:// URI then travels the code path a bare absolute path does.
std::string file_uri_to_path(std::string_view uri);

// A path no admitting directory contains is unreachable, and one contained but not a regular file is absent; only the
// latter is the missing-asset policy's. The absolute form is also admitted through the source layers. spelling is a
// relative reference written beside the document, empty otherwise, and only it can follow a link out.
std::optional<std::string> resolve_contained(const std::filesystem::path &candidate, const std::filesystem::path &spelling, asset_uri_form form, parse_context &ctx,
                                             const source_location &loc, const std::string &uri);

// Empty only once a diagnostic has said why: no form a description can author leaves without a path or a diagnostic.
std::optional<std::string> resolve_asset_uri(const std::string &uri, parse_context &ctx,
                                             const source_location &loc);

}

#endif
