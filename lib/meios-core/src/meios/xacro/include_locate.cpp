#include "include_locate.h"
#include "include_target.h"

#include "meios/io/containment.h"
#include "meios/io/path_grammar.h"
#include "meios/io/source_stack.h"
#include "meios/io/source_handle.h"
#include "meios/io/source_lookup.h"
#include "meios/io/admitted_roots.h"
#include "meios/io/trimmed_element.h"

#include <string>
#include <utility>
#include <optional>
#include <algorithm>
#include <filesystem>
#include <string_view>
#include <system_error>

namespace meios::detail
{

namespace
{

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
    if(!found && ends_lookup(found.error()))
        return found.error();
    return std::nullopt;
}

std::string refused_by_source(std::string_view package, const operation_failure &cause)
{
    return "package \"" + std::string(package) + "\", which its source could not " + std::string(to_string(cause.operation)) + ": " + cause.native.message();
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

bool declined_by_containment(source_stack &sources, std::string_view package, std::string_view relative)
{
    for(source_handle &layer : sources.layers())
    {
        // A layer with a tree tells a missing file from a refused one itself, and its disk may fold the case of a name.
        if(unpacked_by(layer) || !layer.names_paths() || !layer.answers(package, ""))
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
