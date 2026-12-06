#include "host_walk.h"
#include "layer_package.h"

#include "meios/io/source_stack.h"
#include "meios/io/source_handle.h"
#include "meios/io/package_source.h"

#include <string>
#include <vector>
#include <optional>
#include <algorithm>
#include <filesystem>
#include <string_view>
#include <system_error>

namespace meios::detail
{

namespace
{

bool names_directory(const std::optional<std::filesystem::path> &held, const std::filesystem::path &directory)
{
    std::error_code error;
    return held && std::filesystem::equivalent(*held, directory, error) && !error;
}

// A layer is asked for a path only once it answers, so a lookup it would reject is never made and nothing is logged.
bool holds_at(source_stack &sources, const std::filesystem::path &directory)
{
    const std::string name = directory.filename().string();
    return std::ranges::any_of(sources.layers(),
                               [&](source_handle &layer) { return layer.names_paths() && layer.answers(name, "") && names_directory(layer.path_of(name, ""), directory); });
}

// A layer that joins packages under its root answers the empty package with that root; every layer
// states the directories it admits besides, such as a ROS entry or a package's manifest directory.
bool configured_with(source_handle &layer, const std::filesystem::path &directory)
{
    if(layer.answers("", "") && names_directory(layer.path_of("", ""), directory))
        return true;
    const std::vector<std::filesystem::path> configured = statement_of(layer).directories;
    return std::ranges::any_of(configured, [&directory](const std::filesystem::path &entry) { return names_directory(entry, directory); });
}

bool configured_with_any(source_stack &sources, const std::filesystem::path &directory)
{
    return std::ranges::any_of(sources.layers(), [&directory](source_handle &layer) { return layer.names_paths() && configured_with(layer, directory); });
}

std::optional<std::filesystem::path> held_ancestor(source_stack &sources, const std::filesystem::path &path)
{
    for(std::filesystem::path directory = path.parent_path(); directory.has_relative_path(); directory = directory.parent_path())
        if(holds_at(sources, directory))
            return directory;
    return std::nullopt;
}

std::optional<std::filesystem::path> configured_ancestor(source_stack &sources, const std::filesystem::path &path)
{
    for(std::filesystem::path directory = path.parent_path(); !directory.empty(); directory = directory.parent_path())
    {
        if(configured_with_any(sources, directory))
            return directory;
        if(!directory.has_relative_path())
            break;
    }
    return std::nullopt;
}

// Asked again through the containment decision, so a spelling the operating system would refuse
// refuses here too, even where its target lies inside the directory.
contained_read_result walked_in(const std::filesystem::path &directory, const std::filesystem::path &landing)
{
    contained_read_result decided = contain_in_directory(directory, landing);
    if(decided && *decided)
        (*decided)->in_named_directory = false;
    return decided;
}

}

contained_read_result admit_layer_package(source_stack &sources, const std::filesystem::path &landing)
{
    if(!landing.is_absolute())
        return std::optional<contained_read>{};
    std::error_code error;
    const std::filesystem::path real = weakly_canonical_as_kept(landing, error);
    if(error)
        return unexpected<operation_failure>({operation_kind::canonicalize, error});
    if(const std::optional<std::filesystem::path> held = held_ancestor(sources, real))
        return walked_in(*held, landing);
    if(const std::optional<std::filesystem::path> configured = configured_ancestor(sources, real))
        return walked_in(*configured, landing);
    return std::optional<contained_read>{};
}

std::optional<operation_failure> refuse_written_join(std::string_view relative, const resolved_asset &hit)
{
    const std::filesystem::path written{std::string(relative)};
    if(!hit.named() || std::ranges::none_of(written, [](const std::filesystem::path &element) { return element == ".."; }))
        return std::nullopt;
    return refuse_by_spelling(*hit.named());
}

}
