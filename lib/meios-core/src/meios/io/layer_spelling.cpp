#include "host_walk.h"
#include "layer_package.h"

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

bool holds_parent_step(const std::filesystem::path &path)
{
    return std::ranges::any_of(path, [](const std::filesystem::path &element) { return element == ".."; });
}

std::filesystem::path compared_directory(const std::filesystem::path &stated)
{
    const std::filesystem::path kept = configured_root(stated);
    if(!holds_parent_step(kept))
        return kept;
    std::error_code error;
    const std::filesystem::path target = std::filesystem::canonical(kept, error);
    return error ? std::filesystem::path{} : target;
}

std::optional<std::filesystem::path> spelled_root(source_handle &layer)
{
    const std::optional<resolved_asset> hit = layer.locate("", "");
    return hit ? std::optional{hit->spelled().value_or(hit->named().value_or(hit->path()))} : std::nullopt;
}

// A directory holding `..` is judged by its target, and a path equal to the directory is not inside it.
bool spelled_inside(std::filesystem::path directory, const std::filesystem::path &path)
{
    directory = compared_directory(directory);
    if(!directory.has_filename())
        directory = directory.parent_path();
    const std::filesystem::path relative = path.lexically_relative(directory);
    return !directory.empty() && !relative.empty() && relative != "." && *relative.begin() != std::filesystem::path("..");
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

std::filesystem::path parent_resolved(const std::filesystem::path &link)
{
    std::error_code error;
    const std::filesystem::path parent = std::filesystem::weakly_canonical(link.parent_path(), error);
    return error ? link : parent / link.filename();
}

template<typename Inside>
bool walked_inside(const std::filesystem::path &landing, const Inside &inside)
{
    const walked_landing walked = walk_landing(landing);
    std::error_code error;
    const std::filesystem::path resolved = walked.links.empty() ? std::filesystem::path{} : std::filesystem::weakly_canonical(*walked.landing, error);
    const auto admits                    = [&inside, &resolved](const climbed_link &link)
    { return (inside(link.spelling) || inside(parent_resolved(link.spelling))) && spelled_inside(link.bound, resolved); };
    return walked.landing && (inside(*walked.landing) || (!error && std::ranges::any_of(walked.links, admits)));
}

}

bool spelled_in_layer(source_stack &sources, const std::filesystem::path &landing)
{
    return walked_inside(landing, [&sources](const std::filesystem::path &path) { return spelled_in_stated(sources, path) || spelled_in_held(sources, path); });
}

bool spelled_in_admitting(const std::vector<std::filesystem::path> &roots, const std::filesystem::path &document, const std::filesystem::path &landing)
{
    const std::vector<std::filesystem::path> directories = admitting_directories(roots, document);
    return walked_inside(landing, [&directories](const std::filesystem::path &path)
                         { return std::ranges::any_of(directories, [&path](const std::filesystem::path &directory) { return spelled_inside(directory, path); }); });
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
