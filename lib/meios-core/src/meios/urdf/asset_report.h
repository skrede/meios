#ifndef HPP_GUARD_MEIOS_URDF_ASSET_REPORT_H
#define HPP_GUARD_MEIOS_URDF_ASSET_REPORT_H

#include "meios/urdf/parse_context.h"

#include "meios/diagnostic/source_location.h"
#include "meios/diagnostic/operation_failure.h"

#include <string>
#include <optional>
#include <filesystem>
#include <string_view>

namespace meios::detail
{

// A source answers where a thing is, never what kind, so the source arm is asked this exactly as the root arms are. A
// directory, a device and a broken link are deliberately alike: none is an asset.
std::optional<std::string> asset_or_missing(const std::filesystem::path &real, parse_context &ctx, const source_location &loc, const std::string &uri);

// Records what a silenced diagnostic would have withdrawn, so the claim answers for the document rather than the log.
void report_missing(parse_context &ctx, const source_location &loc, const std::string &uri);

// The four below refuse at error level whatever the missing-asset policy says, named so a call site reads as a refusal.
// report_cause carries the native failure, so a consumer gets the operating system's own identity.
std::optional<std::string> report_cause(parse_context &ctx, const source_location &loc, const std::string &uri, const operation_failure &cause);

// Names every directory that admits the mesh, the source layers' only where they were asked for it.
void report_unreachable(parse_context &ctx, const source_location &loc, const std::string &uri, bool through_layers);

void report_foreign_scheme(parse_context &ctx, const source_location &loc, const std::string &uri, std::string_view scheme);

void report_foreign_authority(parse_context &ctx, const source_location &loc, const std::string &uri, std::string_view authority);

}

#endif
