#include "asset_uri.h"
#include "asset_place.h"

#include "meios/detail/narrow_text.h"

#include "meios/io/source_stack.h"
#include "meios/io/source_handle.h"
#include "meios/io/source_lookup.h"
#include "meios/io/admitted_roots.h"
#include "meios/io/trimmed_element.h"
#include "meios/io/unpacked_lookup.h"
#include "meios/io/directory_source.h"

#include "meios/xacro/include_locate.h"
#include "meios/xacro/include_target.h"

#include <string>
#include <utility>
#include <optional>
#include <filesystem>
#include <system_error>

namespace meios::detail
{

namespace
{

bool regular(const std::filesystem::path &file)
{
    std::error_code error;
    return std::filesystem::is_regular_file(status_as_kept(file, error));
}

bool same_served_directory(const served_document &one, const served_document &other)
{
    return one.layer == other.layer && one.package == other.package &&
            std::filesystem::path(one.relative).parent_path() == std::filesystem::path(other.relative).parent_path();
}

place_answer answer_of(const source_lookup_result &found, const served_document &sibling, bool layer_alone)
{
    if(!found && found.error().operation == operation_kind::contain)
        return {std::nullopt, {}, std::nullopt, true};
    if(!found)
        return {std::nullopt, {}, found.error(), false};
    if(!*found || !regular((*found)->path()))
        return {std::nullopt, {}, std::nullopt, false};
    const std::filesystem::path &file = (*found)->path();
    return {file, layer_alone ? sibling.package + '/' + sibling.relative : narrow_text(file), std::nullopt, false};
}

}

std::optional<served_document> sibling_spelled(const served_document &served, const std::string &uri)
{
    if(!spelled_without_parent(uri))
        return climbed_sibling(served, uri);
    bool escaped = false;
    return sibling_of(served, normalize_relative(uri, escaped));
}

asset_place place_of(const writing_file &document, const parse_context &ctx)
{
    return {document, absolute_base(document.named).parent_path(), document.served && serves_bytes(ctx.sources, *document.served)};
}

bool same_place(const asset_place &one, const asset_place &other)
{
    if(one.layer_alone || other.layer_alone)
        return one.layer_alone && other.layer_alone && same_served_directory(*one.document.served, *other.document.served);
    std::error_code error;
    return one.directory == other.directory || std::filesystem::equivalent(one.directory, other.directory, error);
}

bool occupied(const asset_place &place, const std::string &uri, const parse_context &ctx)
{
    if(place.layer_alone || place.directory.empty())
        return false;
    const std::filesystem::path candidate = place.directory / uri;
    if(const std::optional<unpacked_kind> kind = kind_in(trees_of(ctx.sources), candidate))
        return *kind != unpacked_kind::missing;
    std::error_code error;
    return std::filesystem::symlink_status(candidate, error).type() != std::filesystem::file_type::not_found;
}

place_answer probe_candidate(const std::filesystem::path &candidate, const std::filesystem::path &document, const parse_context &ctx)
{
    const beside_probe probe = probe_contained(first_container(candidate, document, ctx));
    if(!probe.hit)
        return {std::nullopt, {}, probe.cause, probe.uncontained};
    if(!regular(probe.hit->path()))
        return {std::nullopt, {}, std::nullopt, false};
    return {probe.hit->path(), narrow_text(probe.hit->path()), std::nullopt, false};
}

place_answer probe_layer(const asset_place &place, const std::string &uri, const parse_context &ctx)
{
    const std::optional<served_document> &served = place.document.served;
    if(!served || (!place.layer_alone && !spelled_without_parent(uri)))
        return {std::nullopt, {}, std::nullopt, false};
    const std::optional<served_document> sibling = sibling_spelled(*served, uri);
    if(!sibling)
        return {std::nullopt, {}, std::nullopt, true};
    return answer_of(ctx.sources.layers()[sibling->layer].try_locate(sibling->package, sibling->relative), *sibling, place.layer_alone);
}

place_answer probe_place(const asset_place &place, const std::string &uri, const parse_context &ctx)
{
    if(place.layer_alone)
        return probe_layer(place, uri, ctx);
    place_answer beside = probe_candidate(place.directory / uri, place.document.named, ctx);
    if(beside.file || beside.cause || beside.outside || occupied(place, uri, ctx))
        return beside;
    return probe_layer(place, uri, ctx);
}

std::optional<std::filesystem::path> led_candidate(const std::string &uri, const parse_context &ctx)
{
    if(std::optional<std::filesystem::path> led = led_by_relative_root(uri, ctx.package_roots))
        return led;
    return led_by_relative_root(uri, spelled_layer_roots(ctx.sources));
}

later_answer probe_top_level(const asset_place &top, const std::string &uri, const parse_context &ctx)
{
    if(occupied(top, uri, ctx))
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

}
