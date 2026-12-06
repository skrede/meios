#include "link_follow.h"
#include "layer_package.h"
#include "admitted_roots.h"

#include "meios/io/source_stack.h"
#include "meios/io/source_handle.h"
#include "meios/io/package_source.h"
#include "meios/io/resolved_asset.h"

#include <string>
#include <vector>
#include <iterator>
#include <optional>
#include <algorithm>
#include <filesystem>
#include <system_error>

namespace meios::detail
{

namespace
{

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

std::vector<std::filesystem::path> admitting_directories(const std::vector<std::filesystem::path> &roots, const std::filesystem::path &document)
{
    std::vector<std::filesystem::path> directories;
    if(!document.empty())
    {
        std::error_code error;
        directories.push_back(document.parent_path());
        directories.push_back(std::filesystem::weakly_canonical(document, error).parent_path());
    }
    for(const std::filesystem::path &root : roots)
        directories.push_back(absolute_base(root));
    return directories;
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

}

std::vector<std::filesystem::path> stated_directories(source_handle &layer)
{
    std::vector<std::filesystem::path> stated = statement_of(layer).directories;
    if(!layer.answers("", ""))
        return stated;
    if(const std::optional<std::filesystem::path> root = layer.path_of("", ""))
        stated.push_back(*root);
    if(const std::optional<std::filesystem::path> root = spelled_root(layer))
        stated.push_back(absolute_base(*root));
    return stated;
}

bool spelled_in_layer(source_stack &sources, const std::filesystem::path &landing, link_policy links)
{
    return walked_inside(landing, [&sources](const std::filesystem::path &path) { return spelled_in_stated(sources, path) || spelled_in_held(sources, path); }, links);
}

bool spelled_in_admitting(const std::vector<std::filesystem::path> &roots, const std::filesystem::path &document, const std::filesystem::path &landing, link_policy links)
{
    const std::vector<std::filesystem::path> directories = admitting_directories(roots, document);
    const auto inside                                    = [&directories](const std::filesystem::path &path)
    { return std::ranges::any_of(directories, [&path](const std::filesystem::path &directory) { return spelled_inside(directory, path); }); };
    return walked_inside(landing, inside, links);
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

}
