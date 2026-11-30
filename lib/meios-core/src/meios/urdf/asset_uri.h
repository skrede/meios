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

// Answers the scheme text before "://", or empty when the URI carries no scheme.
std::optional<std::string_view> scheme_of(std::string_view uri);

asset_uri_form classify_asset_uri(std::string_view uri);

// Answers the authority a file:// URI carries, empty for the authority-less spelling and for
// the lenient drive spelling, which is a path rather than a host.
std::string_view file_authority(std::string_view uri);

// Strips the scheme and percent-decodes, so a file:// URI becomes the plain absolute path it
// names and from there travels the identical code path a bare absolute path does.
std::string file_uri_to_path(std::string_view uri);

// A path no admitting directory contains is unreachable and one contained but not a regular file is
// absent; only the second is the missing-asset policy's business. Every form is admitted by the input
// document's directories and the package roots; the absolute form, which a `file://` URI, a find-rendered
// absolute text and a relative text a layer's root leads resolve under, is also admitted through the
// source layers. The spelling is a relative reference as written beside the document, empty otherwise,
// so only it can follow a link out when the caller follows outside links.
std::optional<std::string> resolve_contained(const std::filesystem::path &candidate, const std::filesystem::path &spelling, asset_uri_form form, parse_context &ctx,
                                             const source_location &loc, const std::string &uri);

// Answers the path an asset URI names, or empty once it has said why there is none. Every
// form a description can author reaches it, and none of them leaves without either a path
// or a diagnostic.
std::optional<std::string> resolve_asset_uri(const std::string &uri, parse_context &ctx,
                                             const source_location &loc);

}

#endif
