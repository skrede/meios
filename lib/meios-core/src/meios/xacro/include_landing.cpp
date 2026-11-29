#include "expand_context.h"
#include "include_locate.h"
#include "include_routes.h"
#include "include_target.h"
#include "include_landing.h"
#include "include_optional.h"

#include "meios/io/package_link.h"
#include "meios/io/resolved_asset.h"
#include "meios/io/directory_source.h"

#include "meios/diagnostic/diagnostic_code.h"

#include <pugixml.hpp>

#include <string>
#include <vector>
#include <optional>
#include <algorithm>
#include <filesystem>
#include <system_error>

namespace meios::detail
{

namespace
{

bool spelled_inside(std::filesystem::path directory, const std::filesystem::path &normal)
{
    directory = directory.lexically_normal();
    if(!directory.has_filename())
        directory = directory.parent_path();
    const std::filesystem::path relative = normal.lexically_relative(directory);
    return !directory.empty() && !relative.empty() && *relative.begin() != std::filesystem::path("..");
}

std::vector<std::filesystem::path> landing_roots(const expand_ctx &ctx, const include_target &target)
{
    std::vector<std::filesystem::path> roots(ctx.package_roots.begin(), ctx.package_roots.end());
    if(target.found)
        roots.push_back(target.found->located);
    return roots;
}

std::vector<std::filesystem::path> admitting_directories(const std::vector<std::filesystem::path> &roots, const std::filesystem::path &document)
{
    std::vector<std::filesystem::path> directories;
    if(!document.empty())
    {
        std::error_code error;
        directories.push_back(document.parent_path());
        directories.push_back(std::filesystem::weakly_canonical(document, error).parent_path());
    }
    for(const std::filesystem::path &root : roots)
        directories.push_back(absolute_base(root));
    return directories;
}

// Only a link can carry out a landing whose spelling stays inside a directory that admits it.
bool linked_out(const std::vector<std::filesystem::path> &roots, const std::filesystem::path &document, const std::filesystem::path &landing)
{
    const std::filesystem::path normal = landing.lexically_normal();
    return std::ranges::any_of(admitting_directories(roots, document), [&normal](const std::filesystem::path &directory) { return spelled_inside(directory, normal); });
}

// Through a `..` the operating system may resolve a link first, so a served record of the folded path
// could name a file other than the one opened.
std::optional<served_document> served_by_find(const include_target &target)
{
    const std::filesystem::path rest(target.relative);
    if(!target.found || std::ranges::any_of(rest, [](const std::filesystem::path &element) { return element == ".."; }))
        return std::nullopt;
    bool escaped = false;
    return served_document{ target.found->layer, target.found->package, normalize_relative(target.relative, escaped) };
}

beside_probe probe_package_link(const include_target &target)
{
    if(!target.found)
        return {std::nullopt, std::nullopt, true, false};
    return probe_contained(admit_package_link(target.found->located, target.found->package, target.landing));
}

bool landing_outside(expand_ctx &ctx, pugi::xml_node in, const include_target &target, const resolved_asset &opened, pugi::xml_node out)
{
    const std::filesystem::path &landing = target.landing;
    const beside_probe linked            = probe_package_link(target);
    if(linked.cause)
        return refuse_probe(ctx, in, landing.string(), landing, *linked.cause);
    if(linked.hit)
        return enter_include(ctx, in, located_include{*linked.hit, landing, served_by_find(target)}, out);
    if(ctx.includes.follow_outside_links && linked_out(landing_roots(ctx, target), absolute_base(ctx.scope.active_document()), landing))
        return enter_include(ctx, in, located_include{opened, landing, std::nullopt}, out);
    return fail(ctx, in, diagnostic_code::uncontained_asset,
                "xacro:include target \"" + landing.string() +
                        "\" lands outside every directory that admits it: the one the document that writes it was named in, the one it lives in, "
                        + (target.found ? "each configured package root, and the one its find located" : "and each configured package root"));
}

}

// The filename is opened as written and admitted by where its canonical target lies, the rule a mesh
// or a yaml file read beside its document already follows; a find-led one also inside the directory
// its find located.
bool include_landing(expand_ctx &ctx, pugi::xml_node in, const include_target &target, pugi::xml_node out)
{
    const std::filesystem::path &landing = target.landing;
    const std::string written            = landing.string();
    if(!landing.is_absolute())
        return fail(ctx, in, diagnostic_code::unresolved_include,
                    "xacro:include could not resolve \"" + written + "\": the filename is rooted but not absolute, so it names no single file");
    const std::vector<std::filesystem::path> roots = landing_roots(ctx, target);
    const beside_probe probe                       = probe_beside(absolute_base(ctx.scope.active_document()), written, roots);
    if(probe.cause)
        return refuse_probe(ctx, in, written, landing, *probe.cause);
    const beside_probe as_written = probe_unbounded(landing);
    if(as_written.cause)
        return refuse_probe(ctx, in, written, landing, *as_written.cause);
    if(!as_written.hit)
        return missing_include(ctx, in, "xacro:include could not resolve \"" + written + "\": found nothing where it lands");
    if(probe.hit)
        return enter_include(ctx, in, located_include{*probe.hit, landing, served_by_find(target)}, out);
    return landing_outside(ctx, in, target, *as_written.hit, out);
}

}
