#include "package_link.h"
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

bool package_lies_in(source_handle &layer, const std::string &name, const std::filesystem::path &directory)
{
    if(!layer.answers(name, ""))
        return false;
    const std::optional<std::filesystem::path> held = layer.path_of(name, "");
    return held && names_directory(held->parent_path(), directory);
}

// A layer that joins packages under its root answers the empty package with that root; one that holds
// each package at its own base names the package's directory, whose parent is where it was found.
bool lies_in(source_handle &layer, const std::filesystem::path &directory)
{
    if(layer.answers("", ""))
        return names_directory(layer.path_of("", ""), directory);
    const std::vector<std::string> names = layer.packages();
    return std::ranges::any_of(names, [&layer, &directory](const std::string &name) { return package_lies_in(layer, name, directory); });
}

bool packages_lie_in(source_stack &sources, const std::filesystem::path &directory)
{
    return std::ranges::any_of(sources.layers(), [&directory](source_handle &layer) { return layer.names_paths() && lies_in(layer, directory); });
}

std::optional<held_directory> held_ancestor(source_stack &sources, const std::filesystem::path &path)
{
    for(std::filesystem::path directory = path.parent_path(); directory.has_relative_path(); directory = directory.parent_path())
        if(const std::optional<link_rule> rule = holds_at(sources, directory))
            return held_directory{directory, *rule};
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

link_rule layer_link_rule(const source_handle &layer)
{
    return layer.capabilities().kind == source_kind::bundle ? link_rule::none : link_rule::same_package;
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
    if(packages_lie_in(sources, real.parent_path()))
        return walked_in(real.parent_path(), landing);
    const std::optional<held_directory> reached = held_ancestor(sources, landing.lexically_normal());
    if(!reached || reached->rule == link_rule::none)
        return std::optional<contained_read>{};
    const contained_read_result linked = admit_package_link(reached->directory, reached->directory.filename().string(), landing);
    return linked && *linked ? walked_in((*linked)->root, landing) : linked;
}

std::optional<operation_failure> refuse_written_join(std::string_view relative, const resolved_asset &hit)
{
    const std::filesystem::path written{std::string(relative)};
    if(!hit.named() || std::ranges::none_of(written, [](const std::filesystem::path &element) { return element == ".."; }))
        return std::nullopt;
    return refuse_by_spelling(*hit.named());
}

}
