#include "glob_match.h"
#include "include_glob.h"
#include "served_lookup.h"
#include "expand_context.h"
#include "include_locate.h"
#include "include_routes.h"
#include "include_target.h"
#include "include_optional.h"

#include "meios/io/source_stack.h"
#include "meios/io/resolved_asset.h"
#include "meios/io/directory_source.h"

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
    const std::string reason  = std::string(to_string(cause.operation)) + " failed: " + cause.native.message();
    const std::string message = "xacro:include could not look for \"" + spelling + "\" at \"" + looked.string() + "\": " + reason;
    if(ends_lookup(cause))
        return fail(ctx, locate(ctx, in), diagnostic_code::unresolved_include, cause, message);
    return missing_include(ctx, in, message, cause, reason);
}

bool refuse_uncontained(expand_ctx &ctx, pugi::xml_node in, const std::string &written)
{
    return fail(ctx, in, diagnostic_code::uncontained_asset,
                "xacro:include target \"" + written +
                        "\" lands outside every directory that admits it: the directories of the document that writes it and of the top-level document, each "
                        "configured package root and each directory a source layer holds");
}

beside_probe probe_anchor(const expand_ctx &ctx, const std::filesystem::path &anchor, const std::string &written)
{
    const std::filesystem::path document = absolute_base(ctx.scope.active_document());
    if(document.empty())
        return probe_in_directory(anchor, written, ctx.admitted);
    return probe_beside(document, written, ctx.admitted);
}

namespace
{

// A served document anchors its relative reads where its lookup joined it, while the canonical path
// stays its identity; a layer that joined no path anchors at the one it located.
std::filesystem::path served_name(const resolved_asset &hit)
{
    return hit.named().value_or(hit.path());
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

std::optional<resolved_asset> served_answer(expand_ctx &ctx, const std::optional<served_document> &sibling)
{
    return sibling ? probe_served(ctx.sources, *sibling) : std::nullopt;
}

// No configured source is asked by the relative name: a same-named file in an unrelated package would stand in for a missing or misspelled one.
bool include_sibling(expand_ctx &ctx, pugi::xml_node in, const std::optional<served_document> &sibling, const std::optional<resolved_asset> &served, bool looked_beside,
                     const std::string &written, pugi::xml_node out)
{
    if(served)
        return enter_include(ctx, in, located_include{ *served, served_name(*served), sibling }, out);
    const include_lookups asked{ looked_beside, sibling ? std::optional<std::string>{ sibling->package } : std::nullopt };
    return missing_include(ctx, in, unresolved_message({}, {}, written, asked));
}

// A byte-served document has no links, so its sibling is the file named; the layer answers alone, since its scratch
// mirror holds a file only once something made the layer write it.
bool include_served_bytes(expand_ctx &ctx, pugi::xml_node in, const std::string &normalized, const std::string &written, pugi::xml_node out)
{
    if(!spelled_without_parent(written))
        return include_served_climb(ctx, in, *ctx.served, written, out);
    const std::optional<served_document> sibling = sibling_of(*ctx.served, normalized);
    return include_sibling(ctx, in, sibling, served_answer(ctx, sibling), false, written, out);
}

std::optional<served_document> served_sibling(const expand_ctx &ctx, const std::string &normalized, const std::string &written)
{
    if(ctx.served && spelled_without_parent(written))
        return sibling_of(*ctx.served, normalized);
    return std::nullopt;
}

bool refuse_package_uncontained(expand_ctx &ctx, pugi::xml_node in, const std::string &package, const std::string &written)
{
    return fail(ctx, in, diagnostic_code::uncontained_asset, "xacro:include target \"package://" + package + '/' + written + "\" leads out of every directory its source admits");
}

bool refuse_package(expand_ctx &ctx, pugi::xml_node in, const std::string &package, const std::string &written, const operation_failure &cause)
{
    if(cause.operation == operation_kind::contain)
        return refuse_package_uncontained(ctx, in, package, written);
    return fail(ctx, locate(ctx, in), diagnostic_code::unresolved_include, cause,
                "xacro:include target \"package://" + package + '/' + written + "\" is in " + refused_by_source(package, cause));
}

bool include_missing(expand_ctx &ctx, pugi::xml_node in, const std::string &package, const std::string &normalized, const std::string &written, const std::string &relative)
{
    if(declined_by_containment(ctx.sources, package, relative))
        return refuse_package_uncontained(ctx, in, package, written);
    const include_lookups asked{false, std::nullopt};
    const std::string message = unresolved_message(package, normalized, written, asked);
    if(ctx.optional_include && missing_from_sources(ctx.sources, package))
        return missing_include(ctx, in, message);
    return fail(ctx, in, diagnostic_code::unresolved_include, message);
}

}

bool reads_served_bytes(const expand_ctx &ctx)
{
    return ctx.served && serves_bytes(ctx.sources, *ctx.served);
}

void note_served_bytes(expand_ctx &ctx, const std::filesystem::path &document)
{
    if(reads_served_bytes(ctx))
        ctx.session.served_as_bytes.insert(document);
}

bool include_from_sources(expand_ctx &ctx, pugi::xml_node in, const std::string &package, const std::string &normalized, const std::string &written, pugi::xml_node out)
{
    const std::string relative = package_lookup(normalized, written);
    served_lookup found        = locate_served(ctx.sources, package, relative, ctx.log);
    if(!found)
        return refuse_package(ctx, in, package, written, found.error());
    if(!*found)
        return include_missing(ctx, in, package, normalized, written, relative);
    served_hit &hit = **found;
    const served_document document{hit.layer, package, normalized};
    const bool keeps_record = spelled_without_parent(written) || serves_bytes(ctx.sources, document);
    const std::filesystem::path named = served_name(hit.asset);
    return enter_include(ctx, in, located_include{std::move(hit.asset), named, keeps_record ? std::optional{document} : std::nullopt}, out);
}

bool include_probed(expand_ctx &ctx, pugi::xml_node in, const std::filesystem::path &anchor, const std::string &normalized, const std::string &written, const beside_probe &probe,
                    bool pattern, pugi::xml_node out)
{
    if(probe.cause)
        return pattern && !ends_lookup(*probe.cause) ? glob_beside(ctx, in, anchor, written, out) : refuse_probe(ctx, in, written, anchor / written, *probe.cause);
    if(probe.uncontained)
        return refuse_uncontained(ctx, in, written);
    const std::optional<served_document> sibling = served_sibling(ctx, normalized, written);
    if(probe.hit)
        return enter_include(ctx, in, located_include{ *probe.hit, anchor / written, probe.in_named_directory ? sibling : std::nullopt }, out);
    const std::optional<resolved_asset> served = served_answer(ctx, sibling);
    if(pattern && !served)
        return glob_beside(ctx, in, anchor, written, out);
    return include_sibling(ctx, in, sibling, served, true, written, out);
}

// Joined as written and judged by where its canonical target lies, so a target outside every admitted root refuses and
// is looked for nowhere else; a spelling naming nothing, a dangling link among them, falls through to the serving layer.
bool include_beside(expand_ctx &ctx, pugi::xml_node in, const std::filesystem::path &anchor, const std::string &normalized, const std::string &written, pugi::xml_node out)
{
    if(reads_served_bytes(ctx))
        return include_served_bytes(ctx, in, normalized, written, out);
    return include_probed(ctx, in, anchor, normalized, written, probe_anchor(ctx, anchor, written), has_glob_magic(written), out);
}

}
