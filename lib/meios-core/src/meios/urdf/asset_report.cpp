#include "asset_report.h"

#include "meios/io/host_walk.h"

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

std::optional<std::string> asset_or_missing(const std::filesystem::path &real, parse_context &ctx, const source_location &loc, const std::string &uri)
{
    std::error_code ec;
    if(std::filesystem::is_regular_file(status_as_kept(real, ec)))
        return real.string();
    report_missing(ctx, loc, uri);
    return std::nullopt;
}

void report_missing(parse_context &ctx, const source_location &loc, const std::string &uri)
{
    if(ctx.on_missing == missing_asset::skip)
    {
        ctx.withheld |= cleared_by(diagnostic_code::unresolved_asset);
        return;
    }
    const level lvl = ctx.on_missing == missing_asset::fail ? level::error : level::warn;
    ctx.log.log(lvl, diagnostic_code::unresolved_asset, loc, "could not resolve asset '" + uri + "'");
}

std::optional<std::string> report_cause(parse_context &ctx, const source_location &loc, const std::string &uri, const operation_failure &cause)
{
    ctx.log.log(level::error, diagnostic_code::unresolved_asset, loc, cause, "cannot resolve asset '" + uri + "': " + cause.native.message());
    return std::nullopt;
}

void report_unreachable(parse_context &ctx, const source_location &loc, const std::string &uri, bool through_layers)
{
    const std::string admitting = through_layers ? "each configured package root, each package directory a source layer holds, and anywhere under each directory a source "
                                                   "layer was configured with or found one in"
                                                 : "and each configured package root";
    ctx.log.log(level::error, diagnostic_code::uncontained_asset, loc,
                "asset '" + uri + "' lands outside every directory that admits it: the one its input document was named in, the one that document lives in, " + admitting);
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
