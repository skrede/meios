#include "asset_uri.h"
#include "asset_report.h"

#include "meios/io/containment.h"
#include "meios/io/admitted_roots.h"

#include <string>
#include <optional>
#include <filesystem>

namespace meios::detail
{

// Most meshes lie beside their document or under a package root, so the source layers' directories, which a ROS
// install lists by the hundred, and the package roots' manifest directories are canonicalized only for a candidate
// those do not hold.
contained_read_result first_container(const std::filesystem::path &candidate, const std::filesystem::path &document, const parse_context &ctx)
{
    root_set roots;
    admit_document(roots, document);
    if(document != ctx.document)
        admit_document(roots, ctx.document);
    admit_package_roots(roots, ctx.package_roots, false);
    admit_unpacked(roots, ctx.sources);
    contained_read_result near = contain(candidate, roots);
    if(near && *near && !(*near)->absent)
        return near;
    admit_package_roots(roots, ctx.package_roots, true);
    admit_layers(roots, ctx.sources);
    return contain(candidate, roots);
}

std::optional<std::string> resolve_contained(const std::filesystem::path &candidate, parse_context &ctx, const source_location &loc, const std::string &uri)
{
    const contained_read_result contained = first_container(candidate, ctx.document, ctx);
    if(!contained)
        return report_cause(ctx, loc, uri, contained.error());
    if(*contained && (*contained)->absent)
    {
        report_missing(ctx, loc, uri);
        return std::nullopt;
    }
    if(*contained)
        return asset_or_missing((*contained)->real, ctx, loc, uri);
    report_unreachable(ctx, loc, uri);
    return std::nullopt;
}

}
