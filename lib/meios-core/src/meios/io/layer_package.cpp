#include "package_link.h"
#include "layer_package.h"

#include "meios/io/source_stack.h"
#include "meios/io/source_handle.h"
#include "meios/io/package_source.h"

#include <string>
#include <vector>
#include <iterator>
#include <optional>
#include <algorithm>
#include <filesystem>
#include <string_view>
#include <system_error>

namespace meios::detail
{

namespace
{

struct held_directory
{
    std::filesystem::path directory;
    link_rule rule;
};

bool names_directory(const std::optional<std::filesystem::path> &held, const std::filesystem::path &directory)
{
    std::error_code error;
    return held && std::filesystem::equivalent(*held, directory, error) && !error;
}

// A layer is asked for a path only once it answers, so a lookup it would reject is never made and nothing is logged.
std::optional<link_rule> holds_at(source_stack &sources, const std::filesystem::path &directory)
{
    const std::string name = directory.filename().string();
    for(source_handle &layer : sources.layers())
        if(layer.names_paths() && layer.answers(name, "") && names_directory(layer.path_of(name, ""), directory))
            return layer_link_rule(layer);
    return std::nullopt;
}

// A layer that joins packages under its root answers the empty package with that root; the ROS layer
// states its entries, the directories under them it found package directories in, and those between.
bool configured_with(source_handle &layer, const std::filesystem::path &directory)
{
    if(layer.answers("", ""))
        return names_directory(layer.path_of("", ""), directory);
    const std::vector<std::filesystem::path> configured = statement_of(layer).directories;
    return std::ranges::any_of(configured, [&directory](const std::filesystem::path &entry) { return names_directory(entry, directory); });
}

bool configured_with_any(source_stack &sources, const std::filesystem::path &directory)
{
    return std::ranges::any_of(sources.layers(), [&directory](source_handle &layer) { return layer.names_paths() && configured_with(layer, directory); });
}

std::optional<held_directory> held_ancestor(source_stack &sources, const std::filesystem::path &path)
{
    for(std::filesystem::path directory = path.parent_path(); directory.has_relative_path(); directory = directory.parent_path())
        if(const std::optional<link_rule> rule = holds_at(sources, directory))
            return held_directory{directory, *rule};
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

std::optional<std::filesystem::path> spelled_root(source_handle &layer)
{
    const std::optional<resolved_asset> hit = layer.locate("", "");
    return hit ? std::optional{hit->spelled().value_or(hit->named().value_or(hit->path()))} : std::nullopt;
}

bool spelled_as_stated_or_target(const std::filesystem::path &directory, const std::filesystem::path &normal)
{
    std::error_code error;
    return spelled_inside(directory, normal) || spelled_inside(std::filesystem::weakly_canonical(directory, error), normal);
}

std::vector<std::filesystem::path> stated_directories(source_handle &layer)
{
    if(!layer.answers("", ""))
        return statement_of(layer).directories;
    std::vector<std::filesystem::path> stated;
    if(const std::optional<std::filesystem::path> root = layer.path_of("", ""))
        stated.push_back(*root);
    if(const std::optional<std::filesystem::path> root = spelled_root(layer))
        stated.push_back(absolute_base(*root));
    return stated;
}

bool spelled_in_stated(source_stack &sources, const std::filesystem::path &normal)
{
    const auto inside = [&normal](const std::filesystem::path &directory) { return spelled_as_stated_or_target(directory, normal); };
    return std::ranges::any_of(sources.layers(), [&inside](source_handle &layer) { return layer.names_paths() && std::ranges::any_of(stated_directories(layer), inside); });
}

bool spelled_in_held(source_stack &sources, const std::filesystem::path &normal)
{
    for(std::filesystem::path directory = normal.parent_path(); directory.has_relative_path(); directory = directory.parent_path())
    {
        const std::string name = directory.filename().string();
        for(source_handle &layer : sources.layers())
            if(layer.names_paths() && layer.answers(name, ""))
                if(const std::optional<std::filesystem::path> held = layer.path_of(name, ""); held && spelled_as_stated_or_target(*held, normal))
                    return true;
    }
    return false;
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

link_rule layer_link_rule(const source_handle &layer)
{
    return statement_of(layer).same_package_links ? link_rule::same_package : link_rule::none;
}

contained_read_result admit_layer_package(source_stack &sources, const std::filesystem::path &landing)
{
    if(!landing.is_absolute())
        return std::optional<contained_read>{};
    std::error_code error;
    const std::filesystem::path real = std::filesystem::weakly_canonical(landing, error);
    if(error)
        return unexpected<operation_failure>({operation_kind::canonicalize, error});
    if(const std::optional<held_directory> held = held_ancestor(sources, real))
        return walked_in(held->directory, landing);
    if(const std::optional<std::filesystem::path> configured = configured_ancestor(sources, real))
        return walked_in(*configured, landing);
    const std::optional<held_directory> reached = held_ancestor(sources, landing.lexically_normal());
    if(!reached || reached->rule == link_rule::none)
        return std::optional<contained_read>{};
    const contained_read_result linked = admit_package_link(reached->directory, reached->directory.filename().string(), landing);
    return linked && *linked ? walked_in((*linked)->root, landing) : linked;
}

bool spelled_inside(std::filesystem::path directory, const std::filesystem::path &normal)
{
    directory = directory.lexically_normal();
    if(!directory.has_filename())
        directory = directory.parent_path();
    const std::filesystem::path relative = normal.lexically_relative(directory);
    return !directory.empty() && !relative.empty() && *relative.begin() != std::filesystem::path("..");
}

bool spelled_in_layer(source_stack &sources, const std::filesystem::path &landing)
{
    const std::filesystem::path normal = landing.lexically_normal();
    return spelled_in_stated(sources, normal) || spelled_in_held(sources, normal);
}

std::vector<std::filesystem::path> spelled_layer_roots(source_stack &sources)
{
    std::vector<std::filesystem::path> roots;
    for(source_handle &layer : sources.layers())
        if(layer.names_paths())
        {
            if(const std::optional<std::filesystem::path> root = layer.answers("", "") ? spelled_root(layer) : std::nullopt)
                roots.push_back(*root);
            std::ranges::copy(statement_of(layer).spelled_roots, std::back_inserter(roots));
        }
    return roots;
}

std::optional<operation_failure> refuse_written_join(std::string_view relative, const resolved_asset &hit)
{
    const std::filesystem::path written{std::string(relative)};
    if(!hit.named() || std::ranges::none_of(written, [](const std::filesystem::path &element) { return element == ".."; }))
        return std::nullopt;
    return refuse_by_spelling(*hit.named());
}

}
