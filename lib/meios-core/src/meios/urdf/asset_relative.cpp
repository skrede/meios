#include "asset_uri.h"
#include "asset_place.h"
#include "urdf_detail.h"
#include "asset_rebase.h"
#include "asset_report.h"

#include "meios/detail/asset_origins.h"

#include "meios/diagnostic/operation_failure.h"

#include <pugixml.hpp>

#include <string>
#include <utility>
#include <optional>
#include <filesystem>

namespace meios::detail
{

namespace
{

// The caller's own relative root names the file too, so finding it beside the top-level document is no surprise.
bool caller_leads_to(const std::filesystem::path &file, const std::string &uri, parse_context &ctx)
{
    const std::optional<std::filesystem::path> led = led_candidate(uri, ctx);
    return led && probe_candidate(*led, ctx.document, ctx).file == file;
}

// Asked first whether anything is there, since a probe that misses canonicalizes every directory the layers state.
std::optional<place_answer> other_copy(const asset_place &top, const std::string &uri, const std::filesystem::path &used, const parse_context &ctx)
{
    place_answer there = occupied(top, uri, ctx) ? probe_candidate(top.directory / uri, top.document.named, ctx) : probe_layer(top, uri, ctx);
    return !there.file || there.file == used ? std::nullopt : std::optional{std::move(there)};
}

resolved_reference use_later(const std::string &uri, const asset_place &writing, const place_answer &here, const later_answer &later, parse_context &ctx, const source_location &loc)
{
    if(here.cause)
        warn_unread_beside(ctx, loc, uri, writing, *here.cause);
    if(!caller_leads_to(*later.found.file, uri, ctx))
        warn_found_elsewhere(ctx, loc, uri, writing, later.found);
    return {path_text(*later.found.file, ctx, loc, uri), uri};
}

std::optional<std::string> refuse_everywhere(const std::string &uri, const asset_place &writing, const asset_place &top, const place_answer &here, const later_answer &later,
                                             parse_context &ctx, const source_location &loc)
{
    if(here.cause)
        return report_cause(ctx, loc, uri, *here.cause);
    if(later.found.cause)
        return report_cause(ctx, loc, uri, *later.found.cause);
    if(later.found.outside)
        report_unreachable(ctx, loc, uri);
    else
        report_missing_beside(ctx, loc, uri, writing, top, later.led);
    return std::nullopt;
}

// A find under a relative root such as `../ws` writes a climbing text too, and the caller granted that root, so a file it
// leads to is no escape.
std::optional<std::string> resolve_outside(const std::string &uri, const asset_place &writing, parse_context &ctx, const source_location &loc)
{
    if(writing.layer_alone)
        if(const std::optional<std::filesystem::path> led = led_candidate(uri, ctx))
            if(const place_answer granted = probe_candidate(*led, writing.document.named, ctx); granted.file)
                return path_text(*granted.file, ctx, loc, uri);
    report_unreachable_beside(ctx, loc, uri, writing);
    return std::nullopt;
}

resolved_reference resolve_between(const std::string &uri, const asset_place &writing, const asset_place &top, parse_context &ctx, const source_location &loc)
{
    const place_answer here = probe_place(writing, uri, ctx);
    if(here.cause && ends_lookup(*here.cause))
        return {report_cause(ctx, loc, uri, *here.cause), uri};
    if(here.outside)
    {
        const std::optional<std::string> granted = resolve_outside(uri, writing, ctx, loc);
        return {granted, granted ? text_from_top({uri, writing, *granted, false}, top, ctx, loc) : uri};
    }
    if(here.file)
    {
        if(const std::optional<place_answer> passed = other_copy(top, uri, *here.file, ctx))
            warn_two_copies(ctx, loc, uri, writing, here, *passed);
        return {path_text(*here.file, ctx, loc, uri), rebased_text({uri, writing, *here.file, writing.layer_alone}, top, ctx, loc)};
    }
    const later_answer later = probe_top_level(top, uri, ctx);
    if(later.found.file)
        return use_later(uri, writing, here, later, ctx, loc);
    return {refuse_everywhere(uri, writing, top, here, later, ctx, loc), uri};
}

std::optional<std::string> resolve_alone(const std::string &uri, const asset_place &place, parse_context &ctx, const source_location &loc)
{
    if(occupied(place, uri, ctx))
        return resolve_contained(place.directory / uri, ctx, loc, uri);
    const place_answer served = probe_layer(place, uri, ctx);
    if(served.file)
        return path_text(*served.file, ctx, loc, uri);
    if(served.cause)
        return report_cause(ctx, loc, uri, *served.cause);
    if(served.outside)
        return resolve_outside(uri, place, ctx, loc);
    if(const std::optional<std::filesystem::path> led = led_candidate(uri, ctx))
        return resolve_contained(*led, ctx, loc, uri);
    if(!place.layer_alone)
        return resolve_contained(place.directory / uri, ctx, loc, uri);
    report_missing_served(ctx, loc, uri, place);
    return std::nullopt;
}

}

writing_file writer_of(const parse_context &ctx, pugi::xml_node node)
{
    return ctx.origins ? ctx.origins->get().writer_of(node) : writing_file{ctx.document, std::nullopt};
}

writing_file top_level_file(const parse_context &ctx)
{
    return ctx.origins ? ctx.origins->get().top_level() : writing_file{ctx.document, std::nullopt};
}

// The written form must not change what a path may reach, so a relative path is joined to a document's directory and held
// to the absolute path's containment rule. A find renders a relative root as configured, so its text may reach a mesh
// from a document outside the working directory.
resolved_reference resolve_relative(const std::string &uri, const writing_file &writer, parse_context &ctx, const source_location &loc)
{
    const asset_place top     = place_of(top_level_file(ctx), ctx);
    const asset_place writing = place_of(writer, ctx);
    const bool nowhere        = writing.directory.empty() && !writing.layer_alone;
    if(!nowhere && !same_place(writing, top))
        return resolve_between(uri, writing, top, ctx, loc);
    // A layer that served an included file in the same directory is asked too, which a reload of the top-level document
    // alone does not repeat.
    const bool borrowed = !top.document.served && writer.served && !occupied(top, uri, ctx);
    const writing_file asked{top.document.named, borrowed ? writer.served : top.document.served};
    const std::optional<std::string> path = resolve_alone(uri, {asked, top.directory, top.layer_alone}, ctx, loc);
    return {path, path && borrowed ? text_from_top({uri, writing, *path, false}, top, ctx, loc) : uri};
}

}
