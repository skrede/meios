#include "asset_uri.h"
#include "asset_place.h"
#include "urdf_detail.h"
#include "asset_report.h"

#include "meios/io/admitted_roots.h"
#include "meios/io/directory_source.h"

#include "meios/xacro/include_locate.h"

#include "meios/detail/asset_origins.h"

#include <pugixml.hpp>

#include <string>
#include <optional>
#include <filesystem>
#include <system_error>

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

// A link to nothing and a status the filesystem could not answer both count as something there.
bool nothing_at(const std::filesystem::path &candidate)
{
    std::error_code error;
    return std::filesystem::symlink_status(candidate, error).type() == std::filesystem::file_type::not_found;
}

// A layer's root leads only a text that begins with it as the caller spelled it, which is what a find of that
// layer writes.
std::optional<std::filesystem::path> led_candidate(const std::string &uri, parse_context &ctx)
{
    if(std::optional<std::filesystem::path> led = led_by_relative_root(uri, ctx.package_roots))
        return led;
    return led_by_relative_root(uri, spelled_layer_roots(ctx.sources));
}

std::optional<std::filesystem::path> led_past(const asset_place &top, const std::string &uri, parse_context &ctx)
{
    return top.directory.empty() || nothing_at(top.directory / uri) ? led_candidate(uri, ctx) : std::nullopt;
}

// Empty where the reference has the top-level place alone. A layer that serves bytes has only a scratch copy on disk,
// and what lies beside that copy depends on what was read before.
std::optional<asset_place> writing_place(const writing_file &writer, const asset_place &top, const parse_context &ctx)
{
    asset_place place = place_of(writer.named);
    if(place.directory.empty() || same_place(place, top) || (writer.served && serves_bytes(ctx.sources, *writer.served)))
        return std::nullopt;
    return place;
}

later_answer look_further(const asset_place &top, const std::string &uri, parse_context &ctx)
{
    if(const std::optional<std::filesystem::path> led = led_past(top, uri, ctx))
        return {probe_candidate(*led, top.document, ctx), led};
    return {probe_place(top, uri, ctx), std::nullopt};
}

// The caller's own relative root names the file too, so finding it beside the top-level document is no surprise.
bool caller_leads_to(const std::filesystem::path &file, const std::string &uri, parse_context &ctx)
{
    const std::optional<std::filesystem::path> led = led_candidate(uri, ctx);
    return led && probe_candidate(*led, ctx.document, ctx).file == file;
}

// Asked first whether anything is there, since a probe that misses canonicalizes every directory the layers state.
std::optional<std::filesystem::path> other_copy(const asset_place &top, const std::string &uri, const std::filesystem::path &used, const parse_context &ctx)
{
    if(nothing_at(top.directory / uri))
        return std::nullopt;
    const place_answer there = probe_place(top, uri, ctx);
    return there.file == used ? std::nullopt : there.file;
}

std::string use_later(const std::string &uri, const asset_place &writing, const place_answer &here, const later_answer &later, parse_context &ctx, const source_location &loc)
{
    if(here.cause)
        warn_unread_beside(ctx, loc, uri, writing, *here.cause);
    if(!caller_leads_to(*later.found.file, uri, ctx))
        warn_found_elsewhere(ctx, loc, uri, writing, *later.found.file);
    return later.found.file->string();
}

std::optional<std::string> refuse_everywhere(const std::string &uri, const asset_place &writing, const place_answer &here, const later_answer &later, parse_context &ctx,
                                             const source_location &loc)
{
    if(here.cause)
        return report_cause(ctx, loc, uri, *here.cause);
    if(later.found.cause)
        return report_cause(ctx, loc, uri, *later.found.cause);
    if(later.found.outside)
        report_unreachable(ctx, loc, uri);
    else
        report_missing_beside(ctx, loc, uri, writing, later.led);
    return std::nullopt;
}

std::optional<std::string> resolve_between(const std::string &uri, const asset_place &writing, const asset_place &top, parse_context &ctx, const source_location &loc)
{
    const place_answer here = probe_place(writing, uri, ctx);
    if(here.outside)
    {
        report_unreachable_beside(ctx, loc, uri, writing);
        return std::nullopt;
    }
    if(here.file)
    {
        if(const std::optional<std::filesystem::path> passed = other_copy(top, uri, *here.file, ctx))
            warn_two_copies(ctx, loc, uri, writing, *here.file, *passed);
        return here.file->string();
    }
    const later_answer later = look_further(top, uri, ctx);
    if(later.found.file)
        return use_later(uri, writing, here, later, ctx, loc);
    return refuse_everywhere(uri, writing, here, later, ctx, loc);
}

}

writing_file writer_of(const parse_context &ctx, pugi::xml_node node)
{
    return ctx.origins ? ctx.origins->get().writer_of(node) : writing_file{ctx.document, std::nullopt};
}

// The written form must not change what a path may reach, so a relative path is joined to a document's directory and held
// to the absolute path's containment rule. A find renders a relative root as configured, so its text may reach a mesh
// from a document outside the working directory.
std::optional<std::string> resolve_relative(const std::string &uri, const writing_file &writer, parse_context &ctx, const source_location &loc)
{
    const asset_place top = place_of(ctx.document);
    if(const std::optional<asset_place> writing = writing_place(writer, top, ctx))
        return resolve_between(uri, *writing, top, ctx, loc);
    if(const std::optional<std::filesystem::path> led = led_past(top, uri, ctx))
        return resolve_contained(*led, ctx, loc, uri);
    return resolve_contained(top.directory / uri, ctx, loc, uri);
}

}
