#include "unpacked_lookup.h"

#include "meios/io/source_stack.h"
#include "meios/io/source_handle.h"
#include "meios/io/package_source.h"

#include <string>
#include <vector>
#include <cstdint>
#include <utility>
#include <optional>
#include <algorithm>
#include <filesystem>
#include <functional>

namespace meios::detail
{

namespace
{

bool climbs_out(const std::filesystem::path &rest)
{
    std::int64_t depth = 0;
    for(const std::filesystem::path &element : rest)
    {
        if(element == "..")
            --depth;
        else if(!element.empty() && element != ".")
            ++depth;
        if(depth < 0)
            return true;
    }
    return false;
}

std::optional<std::filesystem::path> written_rest(const std::filesystem::path &root, const std::filesystem::path &candidate)
{
    auto [below, element] = std::mismatch(root.begin(), root.end(), candidate.begin(), candidate.end());
    if(below != root.end())
        return std::nullopt;
    std::filesystem::path rest;
    for(; element != candidate.end(); ++element)
        rest /= *element;
    return climbs_out(rest) ? std::nullopt : std::optional{std::move(rest)};
}

// As written where that stays in the tree, so a `..` out of a folder the tree does not hold is a miss there rather than
// folded away.
std::optional<std::string> rest_below(const std::filesystem::path &root, const std::filesystem::path &candidate)
{
    const std::optional<std::filesystem::path> folded = folded_rest(root, candidate);
    if(!folded)
        return std::nullopt;
    return generic_utf8(written_rest(root, candidate).value_or(*folded));
}

struct held_path
{
    std::reference_wrapper<unpacked_tree> tree;
    std::string rest;
};

std::optional<held_path> held_in(const unpacked_trees &trees, const std::filesystem::path &path)
{
    for(unpacked_tree &tree : trees)
        if(std::optional<std::string> rest = rest_below(tree.root(), path))
            return held_path{tree, std::move(*rest)};
    return std::nullopt;
}

}

std::optional<std::filesystem::path> folded_rest(const std::filesystem::path &root, const std::filesystem::path &candidate)
{
    std::filesystem::path rest = candidate.lexically_normal().lexically_relative(root);
    return rest.empty() || *rest.begin() == ".." ? std::nullopt : std::optional{std::move(rest)};
}

std::string generic_utf8(const std::filesystem::path &path)
{
    const std::u8string text = path.generic_u8string();
    return {text.begin(), text.end()};
}

unpacked_trees trees_of(const source_stack &sources)
{
    unpacked_trees trees;
    for(const source_handle &layer : sources.layers())
        if(const held_tree tree = unpacked_by(layer))
            trees.push_back(*tree);
    return trees;
}

std::optional<std::filesystem::path> tree_root_of(const unpacked_trees &trees, const std::filesystem::path &path)
{
    for(const unpacked_tree &tree : trees)
        if(folded_rest(tree.root(), path))
            return tree.root();
    return std::nullopt;
}

std::optional<unpacked_kind> kind_in(const unpacked_trees &trees, const std::filesystem::path &path)
{
    const std::optional<held_path> held = held_in(trees, path);
    return held ? std::optional{held->tree.get().kind_of(held->rest)} : std::nullopt;
}

std::optional<std::vector<unpacked_name>> names_in(const unpacked_trees &trees, const std::filesystem::path &folder)
{
    const std::optional<held_path> held = held_in(trees, folder);
    return held ? std::optional{held->tree.get().listed(held->rest)} : std::nullopt;
}

unpacked_answer ask_trees(const unpacked_trees &trees, const std::filesystem::path &candidate)
{
    const std::optional<held_path> held = held_in(trees, candidate);
    return held ? unpacked_answer{held->tree.get().at(held->rest)} : std::nullopt;
}

}
