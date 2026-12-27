#include "include_locate.h"
#include "include_target.h"
#include "substitution_lex.h"
#include "substitution_find.h"
#include "substitution_detail.h"

#include "meios/io/source_stack.h"
#include "meios/io/source_handle.h"
#include "meios/io/resolved_asset.h"
#include "meios/io/directory_source.h"

#include "meios/diagnostic/diagnostic_code.h"

#include <string>
#include <cstddef>
#include <optional>
#include <algorithm>
#include <string_view>

namespace meios::detail
{

namespace
{

std::optional<std::string> refuse(subst_ctx &ctx, diagnostic_code code, const std::string &message)
{
    refuse_terminal(ctx, code, message);
    return std::nullopt;
}

std::optional<std::string> unresolved(subst_ctx &ctx, std::string_view package)
{
    return refuse(ctx, diagnostic_code::unresolved_find, "$(find " + std::string(package) + ") did not resolve");
}

std::string named_text(const resolved_asset &hit)
{
    return hit.spelled().value_or(hit.named().value_or(hit.path())).generic_string();
}

// Each layer is asked quietly and only the one that answers locates, so the find adds no record
// beyond those the include's own lookup makes.
std::optional<found_package> path_named(source_stack &sources, std::string_view package, bool in_span)
{
    for(std::size_t rank = 0; rank < sources.size(); ++rank)
    {
        source_handle &layer = sources.layers()[rank];
        if(!layer.names_paths())
            continue;
        if(const std::optional<resolved_asset> hit = layer.answers(package, "") ? layer.locate(package, "") : std::nullopt)
            return found_package{ std::string(package), named_text(*hit), false, std::nullopt, in_span, rank, absolute_base(hit->named().value_or(hit->path())) };
        if(const std::optional<operation_failure> refusal = package_directory_refusal(layer, package))
            return found_package{ std::string(package), {}, false, refusal, in_span, rank, {} };
    }
    return std::nullopt;
}

bool configures_byte_layer(const source_stack &sources)
{
    return std::ranges::any_of(sources.layers(), [](const source_handle &layer) { return !layer.names_paths(); });
}

std::optional<std::string> find_for_include(subst_ctx &ctx, include_record &record, std::string_view package)
{
    const bool in_span = record.span_offset != 0;
    if(std::optional<found_package> found = path_named(ctx.sources, package, in_span))
    {
        record.found.push_back(*found);
        return found->directory;
    }
    if(!configures_byte_layer(ctx.sources))
        return unresolved(ctx, package);
    if(in_span)
        return refuse(ctx, diagnostic_code::unresolved_include, names_no_directory(package));
    record.found.push_back(found_package{ std::string(package), {}, true, std::nullopt, false, 0, {} });
    return std::string{};
}

}

std::string names_no_directory(std::string_view package)
{
    const std::string find = "$(find " + std::string(package) + ')';
    return find + " names no directory: no layer that names paths holds package \"" + std::string(package)
           + "\", and a layer that serves only bytes is asked for a file only through a leading " + find + " followed by a separator";
}

std::optional<std::string> cmd_find(subst_ctx &ctx, std::string_view rest)
{
    const std::string_view package = rest.substr(0, rest.find(' '));
    if(package.empty())
        return refuse(ctx, diagnostic_code::unresolved_find, "$(find) requires a package name");
    if(package.size() != rest.size())
        return refuse(ctx, diagnostic_code::unresolved_find,
                      "$(find " + std::string(package) + ") takes exactly one package name, but was also given \""
                          + std::string(rest.substr(rest.find_first_not_of(' ', package.size()))) + '"');
    if(only_dots(package))
        return refuse(ctx, diagnostic_code::unresolved_find,
                      "$(find " + std::string(package) + ") did not resolve: a package is named by its name alone, and this name is only dots");
    if(std::ranges::any_of(package, is_separator))
        return refuse(ctx, diagnostic_code::unresolved_find,
                      "$(find " + std::string(package) + ") did not resolve: a package is named by its name alone, and this name holds a path separator");
    if(ctx.include)
        return find_for_include(ctx, *ctx.include, package);
    const std::optional<resolved_asset> hit = ctx.sources.locate(package, "", ctx.log);
    if(!hit)
        return unresolved(ctx, package);
    return named_text(*hit);
}

}
