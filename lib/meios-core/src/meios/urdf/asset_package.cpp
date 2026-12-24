#include "asset_uri.h"
#include "asset_report.h"

#include "meios/io/path_grammar.h"
#include "meios/io/source_stack.h"
#include "meios/io/source_lookup.h"
#include "meios/io/resolved_asset.h"

#include "meios/diagnostic/level.h"
#include "meios/diagnostic/log_sink.h"
#include "meios/diagnostic/diagnostic_code.h"
#include "meios/diagnostic/operation_failure.h"

#include <string>
#include <cstddef>
#include <optional>
#include <string_view>

namespace meios::detail
{

namespace
{

std::optional<std::string> refuse_uncontained(const std::string &uri, parse_context &ctx, const source_location &loc)
{
    ctx.log.log(level::error, diagnostic_code::uncontained_asset, loc, "asset '" + uri + "' leads out of every directory its source admits");
    return std::nullopt;
}

std::optional<std::string> package_result(const std::string &uri, source_lookup_result hit, parse_context &ctx, const source_location &loc)
{
    if(!hit && hit.error().operation == operation_kind::contain)
        return refuse_uncontained(uri, ctx, loc);
    if(!hit)
        return report_cause(ctx, loc, uri, hit.error());
    if(!*hit)
    {
        report_missing(ctx, loc, uri);
        return std::nullopt;
    }
    return asset_or_missing((*hit)->path(), ctx, loc, uri);
}

std::optional<std::string> refuse_malformed(const std::string &uri, std::string_view why, parse_context &ctx, const source_location &loc)
{
    ctx.log.log(level::error, diagnostic_code::malformed_asset_uri, loc, "malformed " + std::string(scheme_of(uri).value_or("")) + ":// asset URI '" + uri + "'" + std::string(why));
    return std::nullopt;
}

}

std::optional<std::string> resolve_package(const std::string &uri, parse_context &ctx, const source_location &loc)
{
    const std::string_view rest = after_scheme(uri);
    const std::size_t slash     = rest.find('/');
    if(slash == std::string_view::npos || slash == 0 || slash + 1 == rest.size() || rest[slash + 1] == '/')
        return refuse_malformed(uri, "", ctx, loc);
    if(const std::string_view fault = package_name_fault(rest.substr(0, slash)); !fault.empty())
        return refuse_malformed(uri, ": a package is named by its name alone, and " + std::string(fault), ctx, loc);
    return package_result(uri, ctx.sources.try_locate(rest.substr(0, slash), rest.substr(slash + 1), loc, ctx.log), ctx, loc);
}

}
