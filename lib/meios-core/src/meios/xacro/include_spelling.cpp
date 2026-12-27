#include "eval_equality.h"
#include "expand_context.h"
#include "include_locate.h"
#include "include_target.h"
#include "include_spelling.h"
#include "structural_detail.h"
#include "substitution_find.h"
#include "substitution_detail.h"

#include "meios/xacro/value.h"
#include "meios/xacro/value_render.h"

#include "meios/detail/article.h"

#include "meios/expected.h"

#include "meios/io/source_stack.h"
#include "meios/io/source_handle.h"

#include "meios/diagnostic/expansion_error.h"
#include "meios/diagnostic/diagnostic_code.h"
#include "meios/diagnostic/operation_failure.h"

#include <pugixml.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <utility>
#include <optional>
#include <algorithm>
#include <filesystem>
#include <string_view>

namespace meios::detail
{

namespace
{

struct spelled
{
    std::string text;
    std::vector<found_package> found;
};

struct package_hit
{
    found_package find;
    std::size_t end;
};

expected<spelled, expansion_error> substitute_whole(expand_ctx &ctx, pugi::xml_node in, std::string_view raw, const std::filesystem::path &document)
{
    subst_ctx whole(ctx.log, ctx.sources, ctx.scope, document, ctx.mode, ctx.backend, ctx.session, locate(ctx, in));
    whole.include = include_record{ {}, 0 };
    std::string text;
    if(!scan(whole, raw, text, 0))
        return unexpected<expansion_error>(whole.terminal.value_or(expansion_error{}));
    return spelled{ std::move(text), std::move(whole.include->found) };
}

// The text of a list reads as a pattern's character class, which matches no file and would include nothing. Only a text
// opening as a collection's does is evaluated again for its value.
bool names_collection(expand_ctx &ctx, pugi::xml_node in, std::string_view raw, std::string_view text, const std::filesystem::path &document)
{
    if(ctx.backend || !exact_expression(raw) || !(text.starts_with('[') || text.starts_with('{')))
        return false;
    bool ok           = true;
    const value named = substitute_arg_value(ctx, in, raw, document, ok);
    if(ok && !holds_container(named))
        return false;
    if(ok)
        fail(ctx, in, diagnostic_code::xacro_structural_error,
             "xacro:include filename=\"" + std::string(raw) + "\" evaluates to " + with_article(kind_name(named.kind())) + ", and a file must be named by text");
    return true;
}

std::string after_separator(std::string_view text)
{
    if(!text.empty() && is_separator(text.front()))
        text.remove_prefix(1);
    return std::string(text);
}

std::string after_separators(std::string_view text)
{
    while(!text.empty() && is_separator(text.front()))
        text.remove_prefix(1);
    return std::string(text);
}

include_target under_located(package_hit hit, std::string_view text)
{
    std::string rest = after_separators(text.substr(hit.end));
    std::filesystem::path landing = hit.find.located / rest;
    return include_target{ {}, std::move(rest), std::move(landing), std::move(hit.find) };
}

std::optional<package_hit> under_found(const std::vector<found_package> &found, std::string_view text)
{
    std::optional<package_hit> longest;
    for(const found_package &each : found)
    {
        const std::optional<std::size_t> end = directory_prefix(text, each.directory);
        if(end && (!longest || *end > longest->end))
            longest = package_hit{ each, *end };
    }
    return longest;
}

// The find's text names the directory layer's copy while the bytes come from a layer above it; the
// shadow note the stack writes for that copy states the disagreement. Only the spelling a byte layer
// alone answers, a find leading the filename outside any span, takes the layer above.
std::optional<include_target> overlaid(expand_ctx &ctx, const package_hit &hit, std::string_view text)
{
    if(hit.find.in_span)
        return std::nullopt;
    std::string rest = after_separators(text.substr(hit.end));
    const std::filesystem::path elements(rest);
    if(std::ranges::any_of(elements, [](const std::filesystem::path &element) { return element == ".."; }))
        return std::nullopt;
    bool escaped = false;
    const std::string normalized = normalize_relative(rest, escaped);
    for(source_handle &layer : ctx.sources.layers().first(hit.find.layer))
        if(!layer.names_paths() && layer.answers(hit.find.package, normalized))
            return include_target{ hit.find.package, std::move(rest), {}, std::nullopt };
    return std::nullopt;
}

// A layer that serves only bytes names no directory, so only a leading find followed by a separator
// can name its file.
std::optional<include_target> byte_served_route(expand_ctx &ctx, pugi::xml_node in, std::string_view raw, const spelled &whole, const found_package &served)
{
    if(whole.found.size() == 1 && (whole.text.empty() || is_separator(whole.text.front())))
        return include_target{ served.package, after_separator(whole.text), {}, std::nullopt };
    fail(ctx, in, diagnostic_code::unresolved_include, "xacro:include could not resolve \"" + std::string(raw) + "\": " + names_no_directory(served.package));
    return std::nullopt;
}

// The first layer naming the package refused its directory, which ends the lookup, so no lower layer's
// copy stands in; a layer serving only bytes is asked first when ranked above it, as the stack would.
std::optional<include_target> refused_route(expand_ctx &ctx, pugi::xml_node in, std::string_view raw, const spelled &whole, const found_package &refused)
{
    if(whole.found.size() == 1 && (whole.text.empty() || is_separator(whole.text.front())))
        if(std::optional<include_target> above = overlaid(ctx, package_hit{ refused, 0 }, whole.text))
            return above;
    if(refused.refusal->operation != operation_kind::contain)
        fail(ctx, locate(ctx, in), diagnostic_code::unresolved_include, *refused.refusal,
             "xacro:include target \"" + std::string(raw) + "\" names " + refused_by_source(refused.package, *refused.refusal));
    else
        fail(ctx, in, diagnostic_code::uncontained_asset,
             "xacro:include target \"" + std::string(raw) + "\" names package \"" + refused.package + "\", whose directory lies outside every directory its source admits");
    return std::nullopt;
}

// A filename is resolved as a path read where it lands: one under a directory a find rendered lands
// under the directory that find's own layer located, so no lower layer's copy of the package stands in.
std::optional<include_target> route(expand_ctx &ctx, pugi::xml_node in, std::string_view raw, spelled whole)
{
    const std::vector<found_package>::const_iterator refused = std::ranges::find_if(whole.found, [](const found_package &each) { return each.refusal.has_value(); });
    if(refused != whole.found.end())
        return refused_route(ctx, in, raw, whole, *refused);
    const std::vector<found_package>::const_iterator served = std::ranges::find_if(whole.found, &found_package::byte_served);
    if(served != whole.found.end())
        return byte_served_route(ctx, in, raw, whole, *served);
    if(std::optional<package_hit> hit = under_found(whole.found, whole.text))
    {
        if(std::optional<include_target> above = overlaid(ctx, *hit, whole.text))
            return above;
        return under_located(std::move(*hit), whole.text);
    }
    std::filesystem::path landing(whole.text);
    if(landing.has_root_path())
        return include_target{ {}, {}, std::move(landing), std::nullopt };
    return include_target{ {}, std::move(whole.text), {}, std::nullopt };
}

}

std::optional<include_target> spell_include(expand_ctx &ctx, pugi::xml_node in, std::string_view raw, const std::filesystem::path &document)
{
    expected<spelled, expansion_error> whole = substitute_whole(ctx, in, raw, document);
    if(!whole)
    {
        record_terminal(ctx, whole.error());
        ctx.ok = false;
        return std::nullopt;
    }
    if(names_collection(ctx, in, raw, whole->text, document))
        return std::nullopt;
    return route(ctx, in, raw, std::move(*whole));
}

}
