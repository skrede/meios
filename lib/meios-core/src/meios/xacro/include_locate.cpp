#include "include_locate.h"
#include "include_target.h"

#include "meios/io/containment.h"
#include "meios/io/path_grammar.h"
#include "meios/io/source_stack.h"
#include "meios/io/source_handle.h"
#include "meios/io/source_lookup.h"
#include "meios/io/admitted_roots.h"
#include "meios/io/package_source.h"
#include "meios/io/trimmed_element.h"

#include <string>
#include <cstddef>
#include <utility>
#include <optional>
#include <algorithm>
#include <filesystem>
#include <functional>
#include <string_view>
#include <system_error>

namespace meios::detail
{

namespace
{

struct observed_layer
{
    std::reference_wrapper<source_handle> layer;
    std::reference_wrapper<std::optional<std::size_t>> served;
    std::reference_wrapper<std::optional<operation_failure>> refusal;
    std::size_t rank;

    capability_descriptor capabilities() const
    {
        return layer.get().capabilities();
    }

    std::optional<resolved_asset> locate(std::string_view package, std::string_view relative)
    {
        std::optional<resolved_asset> found = layer.get().locate(package, relative);
        if(found && !served.get())
            served.get() = rank;
        return found;
    }

    source_lookup_result try_locate(std::string_view package, std::string_view relative)
    {
        source_lookup_result found = layer.get().try_locate(package, relative);
        if(found && !*found)
            if(std::optional<operation_failure> directory = package_directory_refusal(layer.get(), package))
                found = unexpected<operation_failure>(*directory);
        if(found && *found && !served.get())
            served.get() = rank;
        if(!found && found.error().operation == operation_kind::contain)
            refusal.get() = found.error();
        return found;
    }

    bool answers(std::string_view package, std::string_view relative) const
    {
        return layer.get().answers(package, relative);
    }
};

beside_probe probe_status(const std::filesystem::path &candidate, resolved_asset found, bool in_named_directory)
{
    std::error_code error;
    const std::filesystem::file_status status = status_as_kept(candidate, error);
    const bool absent = error == std::errc::no_such_file_or_directory || error == std::errc::not_a_directory;
    if(error && !absent)
        return { std::nullopt, operation_failure{ operation_kind::status, error }, false, false };
    if(absent || !std::filesystem::exists(status))
        return { std::nullopt, std::nullopt, false, false };
    return { std::move(found), std::nullopt, false, in_named_directory };
}

}

std::optional<operation_failure> package_directory_refusal(source_handle &layer, std::string_view package)
{
    if(!layer.names_paths())
        return std::nullopt;
    const source_lookup_result found = layer.try_locate(package, "");
    if(!found && found.error().operation == operation_kind::contain)
        return found.error();
    return std::nullopt;
}

beside_probe probe_contained(const contained_read_result &contained)
{
    if(!contained)
        return { std::nullopt, contained.error(), false, false };
    if(!*contained)
        return { std::nullopt, std::nullopt, true, false };
    if((*contained)->absent)
        return { std::nullopt, std::nullopt, false, false };
    const contained_read &found = **contained;
    return probe_status(found.real, resolved_asset{ found.real, found.root, found.real.lexically_relative(found.root) }, found.in_named_directory);
}

// Logs nothing: a miss falls through to the layer that served the document, and a logged rejection
// would latch as the terminal cause even when that layer then resolves the include.
beside_probe probe_beside(const std::filesystem::path &document, const std::string &spelling, const root_set &roots)
{
    root_set beside;
    admit_document(beside, document);
    return probe_contained(contain(document.parent_path() / spelling, joined(std::move(beside), roots)));
}

beside_probe probe_in_directory(const std::filesystem::path &directory, const std::string &spelling, const root_set &roots)
{
    root_set beside;
    admit(beside, directory, true);
    return probe_contained(contain(directory / spelling, joined(std::move(beside), roots)));
}

served_lookup locate_served(source_stack &sources, std::string_view package, std::string_view relative, log_sink &log)
{
    std::optional<std::size_t> served;
    std::optional<operation_failure> refusal;
    source_stack observed;
    for(std::size_t rank = 0; rank < sources.size(); ++rank)
        observed.push_back(source_handle(observed_layer{sources.layers()[rank], served, refusal, rank}));
    std::optional<resolved_asset> hit = observed.locate(package, relative, log);
    if(hit)
        return std::optional{served_hit{std::move(*hit), *served}};
    if(refusal)
        return unexpected<operation_failure>(*refusal);
    return std::optional<served_hit>{};
}

bool declined_by_containment(source_stack &sources, std::string_view package, std::string_view relative)
{
    for(source_handle &layer : sources.layers())
    {
        if(!layer.names_paths() || !layer.answers(package, ""))
            continue;
        const std::optional<std::filesystem::path> directory = layer.path_of(package, "");
        std::error_code error;
        if(directory && std::filesystem::exists(status_as_kept(*directory / std::string(relative), error)))
            return true;
    }
    return false;
}

bool spelled_without_parent(const std::string &written)
{
    return std::ranges::none_of(std::filesystem::path(written), [](const std::filesystem::path &element) { return element == ".."; });
}

std::string package_lookup(const std::string &normalized, const std::string &written)
{
    return spelled_without_parent(written) ? normalized : written.substr(root_length(written));
}

served_document sibling_of(const served_document &served, const std::string &normalized)
{
    return served_document{ served.layer, served.package, (std::filesystem::path(served.relative).parent_path() / normalized).generic_string() };
}

std::optional<resolved_asset> probe_served(source_stack &sources, const served_document &sibling)
{
    return sources.layers()[sibling.layer].locate(sibling.package, sibling.relative);
}

bool serves_bytes(source_stack &sources, const served_document &served)
{
    return !sources.layers()[served.layer].names_paths();
}

std::optional<served_document> climbed_sibling(const served_document &served, const std::string &written)
{
    bool escaped = false;
    std::string relative = normalize_relative((std::filesystem::path(served.relative).parent_path() / written).generic_string(), escaped);
    if(escaped)
        return std::nullopt;
    return served_document{ served.layer, served.package, std::move(relative) };
}

}
