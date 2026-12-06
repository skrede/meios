#include "admitted_roots.h"

#include "meios/io/source_stack.h"
#include "meios/io/source_handle.h"
#include "meios/io/package_source.h"
#include "meios/io/resolved_asset.h"
#include "meios/io/directory_source.h"

#include <vector>
#include <iterator>
#include <optional>
#include <algorithm>
#include <filesystem>

namespace meios::detail
{

namespace
{

std::optional<std::filesystem::path> spelled_root(source_handle &layer)
{
    const std::optional<resolved_asset> hit = layer.locate("", "");
    return hit ? std::optional{hit->spelled().value_or(hit->named().value_or(hit->path()))} : std::nullopt;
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
