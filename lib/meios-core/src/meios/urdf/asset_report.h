#ifndef HPP_GUARD_MEIOS_URDF_ASSET_REPORT_H
#define HPP_GUARD_MEIOS_URDF_ASSET_REPORT_H

#include "asset_place.h"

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

// The path as a record carries it. On Windows a name the active code page cannot spell has no such text, and
// the asset is then graded as a missing one.
std::optional<std::string> path_text(const std::filesystem::path &file, parse_context &ctx, const source_location &loc, const std::string &uri);

// Records what a silenced diagnostic would have withdrawn, so the claim answers for the document rather than the log.
void report_missing(parse_context &ctx, const source_location &loc, const std::string &uri);

// The miss of a reference its document's layer alone was asked for.
void report_missing_served(parse_context &ctx, const source_location &loc, const std::string &uri, const asset_place &place);

// The miss of a reference looked for in more than one place; led is where the caller's relative root pointed, if one did.
void report_missing_beside(parse_context &ctx, const source_location &loc, const std::string &uri, const asset_place &writing, const asset_place &top,
                           const std::optional<std::filesystem::path> &led);

void warn_unread_beside(parse_context &ctx, const source_location &loc, const std::string &uri, const asset_place &writing, const operation_failure &cause);

void warn_found_elsewhere(parse_context &ctx, const source_location &loc, const std::string &uri, const asset_place &writing, const place_answer &used);

void warn_two_copies(parse_context &ctx, const source_location &loc, const std::string &uri, const asset_place &writing, const place_answer &used,
                     const place_answer &passed);

// For a reference whose file no text is sure to reach from the top-level document.
void warn_unfaithful(parse_context &ctx, const source_location &loc, const std::string &uri, const asset_place &writing, const std::string &text);

// The five below refuse at error level whatever the missing-asset policy says, named so a call site reads as a refusal.
// report_cause carries the native failure, so a consumer gets the operating system's own identity.
std::optional<std::string> report_cause(parse_context &ctx, const source_location &loc, const std::string &uri, const operation_failure &cause);

void report_unreachable(parse_context &ctx, const source_location &loc, const std::string &uri);

void report_unreachable_beside(parse_context &ctx, const source_location &loc, const std::string &uri, const asset_place &writing);

void report_foreign_scheme(parse_context &ctx, const source_location &loc, const std::string &uri, std::string_view scheme);

void report_foreign_authority(parse_context &ctx, const source_location &loc, const std::string &uri, std::string_view authority);

}

#endif
