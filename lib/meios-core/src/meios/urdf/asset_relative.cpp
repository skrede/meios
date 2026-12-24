#include "asset_uri.h"
#include "asset_place.h"
#include "urdf_detail.h"
#include "asset_report.h"

#include "meios/io/admitted_roots.h"
#include "meios/io/directory_source.h"

#include "meios/detail/asset_origins.h"

#include <pugixml.hpp>

#include <string>
#include <utility>
#include <optional>
#include <filesystem>

namespace meios::detail
{

namespace
{

struct later_answer
{
    place_answer found;
    // The candidate under the caller's relative root, where that was looked at instead of the top-level place.
    std::optional<std::filesystem::path> led;
};

// A layer's root leads only a text that begins with it as the caller spelled it, which is what a find of that
// layer writes.
std::optional<std::filesystem::path> led_candidate(const std::string &uri, parse_context &ctx)
{
    if(std::optional<std::filesystem::path> led = led_by_relative_root(uri, ctx.package_roots))
        return led;
    return led_by_relative_root(uri, spelled_layer_roots(ctx.sources));
}

// Beside the top-level document, then under the caller's relative root where nothing is there. A climb out of the package
// of a served one names nothing its layer could hold, so it is a miss here rather than an escape.
later_answer look_further(const asset_place &top, const std::string &uri, parse_context &ctx)
{
    if(occupied(top, uri))
        return {probe_candidate(top.directory / uri, top.document.named, ctx), std::nullopt};
    place_answer served = probe_layer(top, uri, ctx);
    if(served.file || served.cause || (served.outside && !top.layer_alone))
        return {std::move(served), std::nullopt};
    if(const std::optional<std::filesystem::path> led = led_candidate(uri, ctx))
        return {probe_candidate(*led, top.document.named, ctx), led};
    if(top.layer_alone)
        return {place_answer{std::nullopt, {}, std::nullopt, false}, std::nullopt};
    return {probe_candidate(top.directory / uri, top.document.named, ctx), std::nullopt};
}

// The caller's own relative root names the file too, so finding it beside the top-level document is no surprise.
bool caller_leads_to(const std::filesystem::path &file, const std::string &uri, parse_context &ctx)
{
    const std::optional<std::filesystem::path> led = led_candidate(uri, ctx);
    return led && probe_candidate(*led, ctx.document, ctx).file == file;
}

// Asked first whether anything is there, since a probe that misses canonicalizes every directory the layers state.
std::optional<place_answer> other_copy(const asset_place &top, const std::string &uri, const std::filesystem::path &used, const parse_context &ctx)
{
    place_answer there = occupied(top, uri) ? probe_candidate(top.directory / uri, top.document.named, ctx) : probe_layer(top, uri, ctx);
    return !there.file || there.file == used ? std::nullopt : std::optional{std::move(there)};
}

std::string use_later(const std::string &uri, const asset_place &writing, const place_answer &here, const later_answer &later, parse_context &ctx, const source_location &loc)
{
    if(here.cause)
        warn_unread_beside(ctx, loc, uri, writing, *here.cause);
    if(!caller_leads_to(*later.found.file, uri, ctx))
        warn_found_elsewhere(ctx, loc, uri, writing, later.found);
    return later.found.file->string();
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
                return granted.file->string();
    report_unreachable_beside(ctx, loc, uri, writing);
    return std::nullopt;
}

std::optional<std::string> resolve_between(const std::string &uri, const asset_place &writing, const asset_place &top, parse_context &ctx, const source_location &loc)
{
    const place_answer here = probe_place(writing, uri, ctx);
    if(here.outside)
        return resolve_outside(uri, writing, ctx, loc);
    if(here.file)
    {
        if(const std::optional<place_answer> passed = other_copy(top, uri, *here.file, ctx))
            warn_two_copies(ctx, loc, uri, writing, here, *passed);
        return here.file->string();
    }
    const later_answer later = look_further(top, uri, ctx);
    if(later.found.file)
        return use_later(uri, writing, here, later, ctx, loc);
    return refuse_everywhere(uri, writing, top, here, later, ctx, loc);
}

std::optional<std::string> resolve_alone(const std::string &uri, const asset_place &place, parse_context &ctx, const source_location &loc)
{
    if(occupied(place, uri))
        return resolve_contained(place.directory / uri, ctx, loc, uri);
    const place_answer served = probe_layer(place, uri, ctx);
    if(served.file)
        return served.file->string();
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
std::optional<std::string> resolve_relative(const std::string &uri, const writing_file &writer, parse_context &ctx, const source_location &loc)
{
    asset_place top           = place_of(top_level_file(ctx), ctx);
    const asset_place writing = place_of(writer, ctx);
    const bool nowhere        = writing.directory.empty() && !writing.layer_alone;
    if(!nowhere && !same_place(writing, top))
        return resolve_between(uri, writing, top, ctx, loc);
    if(!top.document.served)
        top.document.served = writer.served;
    return resolve_alone(uri, top, ctx, loc);
}

}
