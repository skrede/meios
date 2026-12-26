#include "asset_report.h"

#include "meios/detail/narrow_text.h"

#include "meios/io/trimmed_element.h"

#include "meios/diagnostic/level.h"
#include "meios/diagnostic/claims.h"
#include "meios/diagnostic/log_sink.h"
#include "meios/diagnostic/diagnostic_code.h"

#include <string>
#include <optional>
#include <filesystem>
#include <string_view>
#include <system_error>

namespace meios::detail
{

namespace
{

constexpr std::string_view admitting = "the directories of its document, each configured package root and each directory a source layer holds";

// A document its layer serves as bytes is named by its package, since its path is a scratch copy's.
std::string written_in(const std::string &uri, const asset_place &writing)
{
    const std::string document = writing.layer_alone ? writing.document.served->package + '/' + writing.document.served->relative : narrow_text(writing.document.named);
    return "asset '" + uri + "', written in '" + document + "',";
}

std::string directory_text(const asset_place &place)
{
    if(!place.layer_alone)
        return "'" + narrow_text(place.directory) + "'";
    const std::string under = std::filesystem::path(place.document.served->relative).parent_path().generic_string();
    return (under.empty() ? "" : "'" + under + "' of ") + "the package '" + place.document.served->package + "'";
}

void grade_missing(parse_context &ctx, const source_location &loc, const std::string &message)
{
    if(ctx.on_missing == missing_asset::skip)
    {
        ctx.withheld |= cleared_by(diagnostic_code::unresolved_asset);
        return;
    }
    const level lvl = ctx.on_missing == missing_asset::fail ? level::error : level::warn;
    ctx.log.log(lvl, diagnostic_code::unresolved_asset, loc, message);
}

}

std::optional<std::string> asset_or_missing(const std::filesystem::path &real, parse_context &ctx, const source_location &loc, const std::string &uri)
{
    std::error_code ec;
    if(std::filesystem::is_regular_file(status_as_kept(real, ec)))
        return path_text(real, ctx, loc, uri);
    report_missing(ctx, loc, uri);
    return std::nullopt;
}

std::optional<std::string> path_text(const std::filesystem::path &file, parse_context &ctx, const source_location &loc, const std::string &uri)
try
{
    return file.string();
}
catch(const std::system_error &)
{
    grade_missing(ctx, loc, "could not resolve asset '" + uri + "': its file is '" + narrow_text(file) + "', a path the active code page cannot spell");
    return std::nullopt;
}

void report_missing(parse_context &ctx, const source_location &loc, const std::string &uri)
{
    grade_missing(ctx, loc, "could not resolve asset '" + uri + "'");
}

void report_missing_served(parse_context &ctx, const source_location &loc, const std::string &uri, const asset_place &place)
{
    grade_missing(ctx, loc, "could not resolve asset '" + uri + "': it was looked for in " + directory_text(place) + ", in the source layer that served its document alone");
}

void report_missing_beside(parse_context &ctx, const source_location &loc, const std::string &uri, const asset_place &writing, const asset_place &top,
                           const std::optional<std::filesystem::path> &led)
{
    const std::string places = directory_text(writing) + ", the directory of the file it is written in, and in " + directory_text(top) + ", that of the top-level document";
    const std::string under = led ? ", and as '" + narrow_text(*led) + "' under a configured relative root" : "";
    grade_missing(ctx, loc, "could not resolve asset '" + uri + "': it was looked for in " + places + under);
}

void warn_unread_beside(parse_context &ctx, const source_location &loc, const std::string &uri, const asset_place &writing, const operation_failure &cause)
{
    ctx.log.log(level::warn, diagnostic_code::unresolved_asset, loc, cause,
                written_in(uri, writing) + " cannot be resolved beside that file, so it is looked for elsewhere: " + cause.native.message());
}

void warn_found_elsewhere(parse_context &ctx, const source_location &loc, const std::string &uri, const asset_place &writing, const place_answer &used)
{
    ctx.log.log(level::warn, diagnostic_code::ambiguous_asset_base, loc,
                written_in(uri, writing) + " is used from beside the top-level document, '" + used.shown + "'; move it beside the file that writes it, or name it by its package");
}

void warn_two_copies(parse_context &ctx, const source_location &loc, const std::string &uri, const asset_place &writing, const place_answer &used,
                     const place_answer &passed)
{
    ctx.log.log(level::warn, diagnostic_code::ambiguous_asset_base, loc,
                written_in(uri, writing) + " lies beside that file and beside the top-level document: using '" + used.shown + "', not '" + passed.shown + "'");
}

void warn_unfaithful(parse_context &ctx, const source_location &loc, const std::string &uri, const asset_place &writing, const std::string &text)
{
    ctx.log.log(level::warn, diagnostic_code::ambiguous_asset_base, loc,
                written_in(uri, writing) + " is carried as '" + text + "', since no path from the top-level document is sure to reach its file; a model written out and loaded again may find another file, or none");
}

std::optional<std::string> report_cause(parse_context &ctx, const source_location &loc, const std::string &uri, const operation_failure &cause)
{
    ctx.log.log(level::error, diagnostic_code::unresolved_asset, loc, cause, "cannot resolve asset '" + uri + "': " + cause.native.message());
    return std::nullopt;
}

void report_unreachable(parse_context &ctx, const source_location &loc, const std::string &uri)
{
    ctx.log.log(level::error, diagnostic_code::uncontained_asset, loc, "asset '" + uri + "' lands outside every directory that admits it: " + std::string(admitting));
}

void report_unreachable_beside(parse_context &ctx, const source_location &loc, const std::string &uri, const asset_place &writing)
{
    ctx.log.log(level::error, diagnostic_code::uncontained_asset, loc,
                writing.layer_alone ? written_in(uri, writing) + " leaves the package '" + writing.document.served->package + "', whose layer alone is asked for it"
                                    : written_in(uri, writing) + " lands outside every directory that admits it, so no other copy is used: " + std::string(admitting));
}

void report_foreign_scheme(parse_context &ctx, const source_location &loc, const std::string &uri, std::string_view scheme)
{
    ctx.log.log(level::error, diagnostic_code::unsupported_uri_scheme, loc, "asset '" + uri + "' names the unsupported URI scheme '" + std::string(scheme) + "'");
}

void report_foreign_authority(parse_context &ctx, const source_location &loc, const std::string &uri, std::string_view authority)
{
    ctx.log.log(level::error, diagnostic_code::unsupported_uri_authority, loc, "asset '" + uri + "' names the host '" + std::string(authority) + "', which meios does not reach");
}

}
