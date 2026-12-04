#include "asset_uri.h"
#include "asset_report.h"

#include "meios/io/layer_package.h"
#include "meios/io/directory_source.h"
#include "meios/io/beside_containment.h"

#include <string>
#include <optional>
#include <filesystem>
#include <system_error>

namespace meios::detail
{

namespace
{

bool asks_layers(asset_uri_form form)
{
    return form == asset_uri_form::absolute;
}

// The absolute form, which a relative text a layer's root leads resolves under too, also asks the source layers;
// any other relative text is held to its input document's directories and the package roots, as a relative include is.
contained_path_result first_container(const std::filesystem::path &candidate, asset_uri_form form, const parse_context &ctx)
{
    contained_read_result contained = contain_beside(absolute_base(ctx.document), candidate, ctx.package_roots);
    if(contained && !*contained && asks_layers(form))
        contained = admit_layer_package(ctx.sources, candidate);
    if(!contained)
        return unexpected<operation_failure>(contained.error());
    if(!*contained)
        return std::optional<std::filesystem::path>{};
    return std::optional{(*contained)->real};
}

// A candidate other than a relative reference written beside the document follows a link the include of its spelling would follow;
// such a reference keeps its own follow of a link beside the document.
std::optional<std::filesystem::path> followed_link(const std::filesystem::path &candidate, const std::filesystem::path &spelling, parse_context &ctx)
{
    if(!ctx.includes.follow_outside_links)
        return std::nullopt;
    if(!spelling.empty())
        return ctx.document.empty() ? std::nullopt : beside_link(absolute_base(ctx.document).parent_path(), spelling);
    if(spelled_in_layer(ctx.sources, candidate) || spelled_in_admitting(ctx.package_roots, absolute_base(ctx.document), candidate))
        return candidate;
    return std::nullopt;
}

std::optional<std::string> resolve_followed(const std::filesystem::path &link, parse_context &ctx, const source_location &loc, const std::string &uri)
{
    std::error_code error;
    const std::filesystem::path target = std::filesystem::weakly_canonical(link, error);
    if(error)
        return report_cause(ctx, loc, uri, operation_failure{operation_kind::canonicalize, error});
    return asset_or_missing(target, ctx, loc, uri);
}

}

std::optional<std::string> resolve_contained(const std::filesystem::path &candidate, const std::filesystem::path &spelling, asset_uri_form form, parse_context &ctx,
                                             const source_location &loc, const std::string &uri)
{
    const contained_path_result real = first_container(candidate, form, ctx);
    if(!real)
        return report_cause(ctx, loc, uri, real.error());
    if(*real)
        return asset_or_missing(**real, ctx, loc, uri);
    if(const std::optional<std::filesystem::path> link = followed_link(candidate, spelling, ctx))
        return resolve_followed(*link, ctx, loc, uri);
    report_unreachable(ctx, loc, uri, asks_layers(form));
    return std::nullopt;
}

}
