#include "asset_uri.h"
#include "asset_place.h"
#include "lfs_pointer.h"
#include "asset_rebase.h"
#include "asset_report.h"

#include "meios/bundle/packaged_text.h"

#include "meios/diagnostic/level.h"
#include "meios/diagnostic/log_sink.h"
#include "meios/diagnostic/diagnostic_code.h"

#include <string>
#include <cstddef>
#include <utility>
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
std::optional<std::string> file_uri_candidate(const std::string &uri, parse_context &ctx, const source_location &loc)
{
    const std::string_view authority = file_authority(uri);
    if(!authority.empty() && !local_host(authority))
    {
        report_foreign_authority(ctx, loc, uri, authority);
        return std::nullopt;
    }
    const std::size_t after = std::string_view("file://").size() + authority.size();
    return file_uri_to_path("file://" + uri.substr(after));
}

// Taken from the file where one was found, since the bundle's layout counts the elements of the text and a `..` among them
// would miscount.
std::optional<std::string> packaged_name(const std::string &named, const std::optional<std::string> &path, const parse_context &ctx)
{
    const unpacked_trees trees         = trees_of(ctx.sources);
    std::optional<std::string> written = packaged_reference(trees, named);
    if(!written || !path)
        return written;
    std::optional<std::string> found = packaged_reference(trees, *path);
    return found ? found : written;
}

// A path below an unpacked tree is gone when its layer is, so the text names the file by package, found or not.
resolved_reference carried_absolute(const std::string &uri, const std::string &named, std::optional<std::string> path, const writing_file &writer, parse_context &ctx,
                                    const source_location &loc)
{
    const std::optional<std::string> packaged = packaged_name(named, path, ctx);
    if(packaged && path && !reaches(*packaged, *path, place_of(top_level_file(ctx), ctx), ctx))
        warn_unfaithful(ctx, loc, uri, place_of(writer, ctx), *packaged);
    return {std::move(path), packaged.value_or(uri)};
}

resolved_reference resolve_absolute(const std::string &uri, bool file_scheme, const writing_file &writer, parse_context &ctx, const source_location &loc)
{
    const std::optional<std::string> named = file_scheme ? file_uri_candidate(uri, ctx, loc) : uri;
    if(!named)
        return {std::nullopt, uri};
    const std::filesystem::path candidate(*named);
    if(!candidate.is_absolute())
    {
        ctx.log.log(level::error, diagnostic_code::malformed_asset_uri, loc, "asset '" + uri + "' does not normalize to an absolute path");
        return {std::nullopt, uri};
    }
    return carried_absolute(uri, *named, resolve_contained(candidate, ctx, loc, uri), writer, ctx, loc);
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
            return resolve_absolute(uri, scheme.has_value(), writer, ctx, loc);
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
    return {std::nullopt, classify_asset_uri(uri) == asset_uri_form::absolute ? std::move(found.text) : uri};
}

std::optional<std::string> resolve_asset_uri(const std::string &uri, parse_context &ctx, const source_location &loc)
{
    return resolve_reference(uri, top_level_file(ctx), ctx, loc).path;
}

}
