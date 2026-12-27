#include "glob_match.h"
#include "include_glob.h"
#include "expand_context.h"
#include "include_locate.h"
#include "include_routes.h"
#include "include_target.h"
#include "include_landing.h"
#include "include_optional.h"

#include "meios/io/containment.h"
#include "meios/io/source_stack.h"
#include "meios/io/source_handle.h"
#include "meios/io/admitted_roots.h"
#include "meios/io/resolved_asset.h"
#include "meios/io/directory_source.h"

#include "meios/diagnostic/diagnostic_code.h"
#include "meios/diagnostic/operation_failure.h"

#include <pugixml.hpp>

#include <string>
#include <utility>
#include <optional>
#include <algorithm>
#include <filesystem>

namespace meios::detail
{

namespace
{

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

// A layer stating no directory, such as a caller's own source, has no root covering what its find located, so that
// directory admits the landing the find led; a layer stating its directories is judged by them alone.
root_set admitting(const expand_ctx &ctx, const include_target &target)
{
    root_set roots = ctx.admitted;
    if(!target.found)
        return roots;
    source_handle &layer = ctx.sources.layers()[target.found->layer];
    if(stated_directories(layer).empty())
        admit(roots, target.found->located);
    return roots;
}

// A name the platform refuses to look up is globbed, as one naming nothing is.
bool literal_missed(const beside_probe &probe)
{
    return probe.cause ? !ends_lookup(*probe.cause) : !probe.hit && !probe.uncontained;
}

}

beside_probe probe_landing(const expand_ctx &ctx, const include_target &target, const std::string &written)
{
    const std::filesystem::path document = absolute_base(ctx.scope.active_document());
    if(document.empty())
        return probe_in_directory(absolute_base(ctx.includes.unnamed_document_directory), written, admitting(ctx, target));
    return probe_beside(document, written, admitting(ctx, target));
}

bool enter_landed(expand_ctx &ctx, pugi::xml_node in, const beside_probe &probe, const include_target &target, pugi::xml_node out)
{
    if(!probe.hit)
        return missing_include(ctx, in, "xacro:include could not resolve \"" + target.landing.string() + "\": found nothing where it lands");
    std::optional<served_document> served = served_by_find(target);
    if(served)
        ctx.sources.note_shadows(served->package, served->relative, served->layer + 1, ctx.log);
    return enter_include(ctx, in, located_include{*probe.hit, target.landing, std::move(served)}, out);
}

std::string landing_pattern(const include_target &target)
{
    return target.found ? target.relative : target.landing.relative_path().generic_string();
}

// Opened as written and judged, as a relative include is, by where its canonical target lies; a landing on nothing is a
// missing include wherever it would land.
bool include_landing(expand_ctx &ctx, pugi::xml_node in, const include_target &target, pugi::xml_node out)
{
    const std::filesystem::path &landing = target.landing;
    const std::string written            = landing.string();
    if(!landing.is_absolute())
        return fail(ctx, in, diagnostic_code::unresolved_include,
                    "xacro:include could not resolve \"" + written + "\": the filename is rooted but not absolute, so it names no single file");
    const beside_probe probe = probe_landing(ctx, target, written);
    if(has_glob_magic(landing_pattern(target)) && literal_missed(probe))
        return glob_landing(ctx, in, target, out);
    if(probe.cause)
        return refuse_probe(ctx, in, written, landing, *probe.cause);
    if(probe.uncontained)
        return refuse_uncontained(ctx, in, written);
    return enter_landed(ctx, in, probe, target, out);
}

}
