#include "expand_context.h"
#include "include_locate.h"
#include "include_routes.h"
#include "include_target.h"
#include "include_optional.h"

#include "meios/io/source_stack.h"
#include "meios/io/source_handle.h"
#include "meios/io/layer_package.h"
#include "meios/io/resolved_asset.h"
#include "meios/io/directory_source.h"
#include "meios/io/beside_containment.h"

#include "meios/expected.h"

#include "meios/diagnostic/diagnostic_code.h"
#include "meios/diagnostic/operation_failure.h"

#include <pugixml.hpp>

#include <string>
#include <utility>
#include <optional>
#include <filesystem>

namespace meios::detail
{

// A relative filename is joined onto the directory of the file being processed, or for an unnamed document
// onto the one its caller gave; a spelling that is package-qualified or absolute is not looked for there.
std::filesystem::path beside_anchor(const expand_ctx &ctx, const std::string &package, const std::string &relative)
{
    if(!package.empty() || std::filesystem::path(relative).has_root_path())
        return {};
    const std::filesystem::path &document = ctx.scope.active_document();
    const std::filesystem::path anchor    = document.empty() ? absolute_base(ctx.includes.unnamed_document_directory) : absolute_base(document).parent_path();
    return anchor.is_absolute() ? anchor : std::filesystem::path{};
}

bool refuse_probe(expand_ctx &ctx, pugi::xml_node in, const std::string &spelling, const std::filesystem::path &looked, const operation_failure &cause)
{
    const std::string reason = std::string(to_string(cause.operation)) + " failed: " + cause.native.message();
    return missing_include(ctx, in, "xacro:include could not look for \"" + spelling + "\" at \"" + looked.string() + "\": " + reason, cause, reason);
}

namespace
{

// A served document anchors its relative reads where its lookup joined it, while the canonical path
// stays its identity; a layer that joined no path anchors at the one it located.
std::filesystem::path served_name(const resolved_asset &hit)
{
    return hit.named().value_or(hit.path());
}

// The layer that served the document would not serve where the link points, so it carries no served record, and a followed link's answer is final.
bool include_outside(expand_ctx &ctx, pugi::xml_node in, const std::filesystem::path &linked, const std::string &written, pugi::xml_node out)
{
    const beside_probe probe = probe_unbounded(linked);
    if(probe.cause)
        return refuse_probe(ctx, in, written, linked, *probe.cause);
    if(!probe.hit)
        return missing_include(ctx, in, "xacro:include could not resolve \"" + written + "\": followed a link to \"" + linked.string() + "\" and found nothing there");
    return enter_include(ctx, in, located_include{ *probe.hit, linked, std::nullopt }, out);
}

using followed_link = expected<std::optional<std::filesystem::path>, operation_failure>;

followed_link follow_beside(const expand_ctx &ctx, const std::filesystem::path &anchor, const beside_probe &probe, const std::string &written)
{
    if(!ctx.includes.follow_outside_links || probe.hit)
        return std::optional<std::filesystem::path>{};
    if(probe.uncontained)
        return beside_link(anchor, written);
    followed_link walked = first_beside_link(anchor, written);
    if(!walked || !*walked)
        return walked;
    return beside_link(anchor, written);
}

beside_probe probe_anchor(const expand_ctx &ctx, const std::filesystem::path &anchor, const std::string &written)
{
    const std::filesystem::path document = absolute_base(ctx.scope.active_document());
    if(document.empty())
        return probe_in_directory(anchor, written, ctx.package_roots);
    return probe_beside(document, written, ctx.package_roots);
}

// The layer answers alone: a disk probe would find the file only if something earlier had made the layer write it.
bool include_served_climb(expand_ctx &ctx, pugi::xml_node in, const served_document &document, const std::string &written, pugi::xml_node out)
{
    std::optional<served_document> sibling = climbed_sibling(document, written);
    if(!sibling)
        return fail(ctx, in, diagnostic_code::xacro_structural_error,
                    "xacro:include target \"" + written + "\" climbs out of the package \"" + document.package + "\" that served the document that writes it");
    std::optional<resolved_asset> served = probe_served(ctx.sources, *sibling);
    if(!served)
        return missing_include(ctx, in, "xacro:include could not resolve \"" + written + "\": looked for it in the package \"" + sibling->package + "\" that served the document that writes it");
    const std::filesystem::path named = served_name(*served);
    return enter_include(ctx, in, located_include{ std::move(*served), named, std::move(*sibling) }, out);
}

// No configured source is asked by the relative name: a same-named file in an unrelated package would stand in for a missing or misspelled one.
bool include_sibling(expand_ctx &ctx, pugi::xml_node in, const std::optional<served_document> &sibling, bool looked_beside, const std::string &written, pugi::xml_node out)
{
    if(std::optional<resolved_asset> served = sibling ? probe_served(ctx.sources, *sibling) : std::nullopt)
        return enter_include(ctx, in, located_include{ *served, served_name(*served), sibling }, out);
    const include_lookups asked{ looked_beside, sibling ? std::optional<std::string>{ sibling->package } : std::nullopt };
    return missing_include(ctx, in, unresolved_message({}, {}, written, asked));
}

// Every layer holding the package is asked, since the overlay walked the spelling under each; the first link found is named.
std::optional<std::string> package_link(source_stack &sources, const std::string &package, const std::string &relative)
{
    for(source_handle &layer : sources.layers())
        if(layer.names_paths() && layer.answers(package, ""))
            if(const std::optional<std::filesystem::path> directory = layer.path_of(package, ""))
                if(std::optional<std::string> link = link_before_parent(*directory, relative))
                    return link;
    return std::nullopt;
}

bool include_missing(expand_ctx &ctx, pugi::xml_node in, const std::string &package, const std::string &normalized, const std::string &written, const std::string &relative)
{
    if(declined_by_containment(ctx.sources, package, relative))
        return fail(ctx, in, diagnostic_code::uncontained_asset, "xacro:include target \"package://" + package + '/' + written + "\" leads out of every directory its source admits");
    const include_lookups asked{false, std::nullopt};
    const std::string message = unresolved_message(package, normalized, written, asked, package_link(ctx.sources, package, relative));
    if(ctx.optional_include && missing_from_sources(ctx.sources, package, relative))
        return missing_include(ctx, in, message);
    return fail(ctx, in, diagnostic_code::unresolved_include, message);
}

}

bool include_from_sources(expand_ctx &ctx, pugi::xml_node in, const std::string &package, const std::string &normalized, const std::string &written, pugi::xml_node out)
{
    const std::string relative = package_lookup(normalized, written);
    std::optional<served_hit> found = locate_served(ctx.sources, package, relative, ctx.log);
    if(!found)
        return include_missing(ctx, in, package, normalized, written, relative);
    if(const std::optional<operation_failure> refused = refuse_written_join(relative, found->asset))
        return refuse_probe(ctx, in, written, *found->asset.named(), *refused);
    const served_document document{ found->layer, package, normalized };
    const bool keeps_record = spelled_without_parent(written) || serves_bytes(ctx.sources, document);
    const std::filesystem::path named = served_name(found->asset);
    return enter_include(ctx, in, located_include{ std::move(found->asset), named, keeps_record ? std::optional{ document } : std::nullopt }, out);
}

// A file beside the document is the one the spelling names, joined as written so a `..` resolves where the operating system resolves it, and no configured root's copy
// stands in for it: a link out of the directory it was named in, the one it lives in and every configured root refuses unless outside links are followed.
// [fs.op.weakly.canonical] decides existence through status(), which follows links, so with them unset a dangling link canonicalizes as an absent file beside the
// document and falls through to the serving layer; followed, where a link on its way leads is the final answer.
bool include_beside(expand_ctx &ctx, pugi::xml_node in, const std::filesystem::path &anchor, const std::string &normalized, const std::string &written, pugi::xml_node out)
{
    // A byte-served document has no links, so its sibling is the file named, and the layer answers alone: its scratch mirror holds one only once something made the layer write it.
    if(ctx.served && serves_bytes(ctx.sources, *ctx.served))
        return include_sibling(ctx, in, sibling_of(*ctx.served, normalized), false, written, out);
    const beside_probe probe = probe_anchor(ctx, anchor, written);
    if(probe.cause)
        return refuse_probe(ctx, in, written, anchor / written, *probe.cause);
    const followed_link link = follow_beside(ctx, anchor, probe, written);
    if(!link)
        return refuse_probe(ctx, in, written, anchor / written, link.error());
    if(*link)
        return include_outside(ctx, in, **link, written, out);
    if(probe.uncontained)
        return fail(ctx, in, diagnostic_code::uncontained_asset,
                    "xacro:include target \"" + written +
                            "\" leaves every directory that admits it: the one the document that writes it was named in, the one it lives in, and each configured package root");
    std::optional<served_document> sibling;
    if(ctx.served && spelled_without_parent(written))
        sibling = sibling_of(*ctx.served, normalized);
    if(probe.hit)
        return enter_include(ctx, in, located_include{ *probe.hit, anchor / written, probe.in_named_directory ? sibling : std::nullopt }, out);
    return include_sibling(ctx, in, sibling, true, written, out);
}

// The spelling is opened joined as written, so `..` resolves against the real directories it passes
// through, and a miss is looked for nowhere else.
bool include_climbing(expand_ctx &ctx, pugi::xml_node in, const std::filesystem::path &anchor, const std::string &written, pugi::xml_node out)
{
    if(ctx.served && serves_bytes(ctx.sources, *ctx.served))
        return include_served_climb(ctx, in, *ctx.served, written, out);
    const std::filesystem::path joined = anchor / written;
    const beside_probe probe = probe_unbounded(joined);
    if(probe.cause)
        return refuse_probe(ctx, in, written, joined, *probe.cause);
    if(!probe.hit)
        return missing_include(ctx, in, "xacro:include could not resolve \"" + written + "\": looked for it at \"" + joined.string() + '"');
    return enter_include(ctx, in, located_include{ *probe.hit, joined, std::nullopt }, out);
}

}
