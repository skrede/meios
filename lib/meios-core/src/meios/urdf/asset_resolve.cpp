#include "asset_uri.h"
#include "lfs_pointer.h"
#include "asset_report.h"

#include "meios/diagnostic/level.h"
#include "meios/diagnostic/log_sink.h"
#include "meios/diagnostic/diagnostic_code.h"

#include <string>
#include <cstddef>
#include <optional>
#include <algorithm>
#include <filesystem>
#include <string_view>

namespace meios::detail
{

namespace
{

char ascii_lower(char c)
{
    return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
}

// RFC 8089 section 2 treats "localhost" as an empty authority. A host is case-insensitive, and its meaning is decided
// here so the parser only reports what a URI carries.
bool local_host(std::string_view authority)
{
    constexpr std::string_view name = "localhost";
    return std::equal(authority.begin(), authority.end(), name.begin(), name.end(), [](char a, char b) { return ascii_lower(a) == b; });
}

// The authority is decided before containment: left in place it becomes a relative path's first component, resolved
// against the working directory.
std::optional<std::filesystem::path> file_uri_candidate(const std::string &uri, parse_context &ctx, const source_location &loc)
{
    const std::string_view authority = file_authority(uri);
    if(!authority.empty() && !local_host(authority))
    {
        report_foreign_authority(ctx, loc, uri, authority);
        return std::nullopt;
    }
    const std::size_t after = std::string_view("file://").size() + authority.size();
    return std::filesystem::path(file_uri_to_path("file://" + uri.substr(after)));
}

std::optional<std::string> resolve_absolute(const std::string &uri, bool file_scheme, parse_context &ctx, const source_location &loc)
{
    std::filesystem::path candidate(uri);
    if(file_scheme)
    {
        const std::optional<std::filesystem::path> named = file_uri_candidate(uri, ctx, loc);
        if(!named)
            return std::nullopt;
        candidate = *named;
    }
    if(!candidate.is_absolute())
    {
        ctx.log.log(level::error, diagnostic_code::malformed_asset_uri, loc, "asset '" + uri + "' does not normalize to an absolute path");
        return std::nullopt;
    }
    return resolve_contained(candidate, ctx, loc, uri);
}

// The scheme is resolved once and carried into the arms, so no arm dereferences a scheme it did not check.
resolved_reference resolve_by_form(const std::string &uri, const writing_file &writer, parse_context &ctx, const source_location &loc)
{
    const std::optional<std::string_view> scheme = scheme_of(uri);
    switch(classify_asset_uri(uri))
    {
        case asset_uri_form::package:
            return {resolve_package(uri, ctx, loc), uri};
        case asset_uri_form::relative:
            return resolve_relative(uri, writer, ctx, loc);
        case asset_uri_form::absolute:
            return {resolve_absolute(uri, scheme.has_value(), ctx, loc), uri};
        case asset_uri_form::foreign_scheme:
            break;
    }
    report_foreign_scheme(ctx, loc, uri, scheme.value_or(std::string_view{}));
    return {std::nullopt, uri};
}

}

// The empty guard sits in the one function every element reaches: an empty reference joined to the document base
// normalizes to that directory, which every later check would admit.
resolved_reference resolve_reference(const std::string &uri, const writing_file &writer, parse_context &ctx, const source_location &loc)
{
    if(uri.empty())
    {
        ctx.log.log(level::error, diagnostic_code::malformed_asset_uri, loc, "asset reference is empty");
        return {std::nullopt, uri};
    }
    resolved_reference found = resolve_by_form(uri, writer, ctx, loc);
    if(!found.path || !is_lfs_pointer(*found.path))
        return found;
    ctx.log.log(level::error, diagnostic_code::lfs_pointer_asset, loc, "resolved asset '" + uri + "' is an unsmudged Git-LFS pointer, not geometry");
    return {std::nullopt, uri};
}

std::optional<std::string> resolve_asset_uri(const std::string &uri, parse_context &ctx, const source_location &loc)
{
    return resolve_reference(uri, top_level_file(ctx), ctx, loc).path;
}

}
