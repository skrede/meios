#include "expand_context.h"
#include "include_locate.h"
#include "include_routes.h"
#include "include_target.h"
#include "include_landing.h"
#include "include_optional.h"

#include "meios/io/package_link.h"
#include "meios/io/source_stack.h"
#include "meios/io/layer_package.h"
#include "meios/io/resolved_asset.h"
#include "meios/io/directory_source.h"

#include "meios/diagnostic/diagnostic_code.h"

#include <pugixml.hpp>

#include <string>
#include <vector>
#include <utility>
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

bool followed(expand_ctx &ctx, const include_target &target)
{
    return linked_out(landing_roots(ctx, target), absolute_base(ctx.scope.active_document()), target.landing) || spelled_in_layer(ctx.sources, target.landing);
}

// Through a `..` the operating system may resolve a link first, so a served record of the folded path
// could name a file other than the one opened.
std::optional<served_document> served_by_find(const include_target &target)
{
    const std::filesystem::path rest(target.relative);
    if(!target.found || std::ranges::any_of(rest, [](const std::filesystem::path &element) { return element == ".."; }))
        return std::nullopt;
    bool escaped = false;
    return served_document{target.found->layer, target.found->package, normalize_relative(target.relative, escaped)};
}

bool enter_landed(expand_ctx &ctx, pugi::xml_node in, const resolved_asset &hit, const include_target &target, pugi::xml_node out)
{
    std::optional<served_document> served = served_by_find(target);
    if(served)
        ctx.sources.note_shadows(served->package, served->relative, served->layer + 1, ctx.log);
    return enter_include(ctx, in, located_include{hit, target.landing, std::move(served)}, out);
}

beside_probe probe_package_link(const expand_ctx &ctx, const include_target &target)
{
    if(!target.found || layer_link_rule(ctx.sources.layers()[target.found->layer]) == link_rule::none)
        return {std::nullopt, std::nullopt, true, false};
    return probe_contained(admit_package_link(target.found->located, target.found->package, target.landing));
}

// The directory a find located admits only what lies inside it; a link out of it is judged later,
// by the package the find named.
beside_probe probe_landing(const expand_ctx &ctx, const include_target &target, const std::string &written)
{
    const std::filesystem::path document = absolute_base(ctx.scope.active_document());
    beside_probe probe                   = document.empty() ? probe_in_directory(absolute_base(ctx.includes.unnamed_document_directory), written, ctx.package_roots)
                                                            : probe_beside(document, written, ctx.package_roots);
    if(!probe.hit && !probe.cause && target.found)
        probe = probe_in_directory(target.found->located, written, {});
    return probe;
}

beside_probe probe_held(expand_ctx &ctx, const include_target &target)
{
    const beside_probe linked = probe_package_link(ctx, target);
    if(linked.cause || linked.hit)
        return linked;
    return probe_contained(admit_layer_package(ctx.sources, target.landing));
}

bool landing_outside(expand_ctx &ctx, pugi::xml_node in, const include_target &target, const resolved_asset &opened, pugi::xml_node out)
{
    const std::filesystem::path &landing = target.landing;
    const beside_probe linked            = probe_held(ctx, target);
    if(linked.cause)
        return refuse_probe(ctx, in, landing.string(), landing, *linked.cause);
    if(linked.hit)
        return enter_landed(ctx, in, *linked.hit, target, out);
    if(ctx.includes.follow_outside_links && followed(ctx, target))
        return enter_include(ctx, in, located_include{opened, landing, std::nullopt}, out);
    return fail(ctx, in, diagnostic_code::uncontained_asset,
                "xacro:include target \"" + landing.string() +
                        "\" lands outside every directory that admits it: the one the document that writes it was named in, the one it lives in, " +
                        (target.found ? "each configured package root, the one its find located" : "each configured package root") +
                        ", each package directory a source layer holds, and anywhere under each directory a source layer was configured with or found one in");
}

}

// The filename is opened as written and admitted by where its canonical target lies, the rule a mesh
// or a yaml file read beside its document already follows; a find-led one also inside the directory
// its find located, and any one inside a package directory a source layer holds or anywhere under a
// directory a source layer was configured with or found a package directory in.
bool include_landing(expand_ctx &ctx, pugi::xml_node in, const include_target &target, pugi::xml_node out)
{
    const std::filesystem::path &landing = target.landing;
    const std::string written            = landing.string();
    if(!landing.is_absolute())
        return fail(ctx, in, diagnostic_code::unresolved_include,
                    "xacro:include could not resolve \"" + written + "\": the filename is rooted but not absolute, so it names no single file");
    const beside_probe probe = probe_landing(ctx, target, written);
    if(probe.cause)
        return refuse_probe(ctx, in, written, landing, *probe.cause);
    const beside_probe as_written = probe_unbounded(landing);
    if(as_written.cause)
        return refuse_probe(ctx, in, written, landing, *as_written.cause);
    if(!as_written.hit)
        return missing_include(ctx, in, "xacro:include could not resolve \"" + written + "\": found nothing where it lands");
    if(probe.hit)
        return enter_landed(ctx, in, *probe.hit, target, out);
    return landing_outside(ctx, in, target, *as_written.hit, out);
}

}
