#ifndef HPP_GUARD_MEIOS_MODEL_MODEL_DETAIL_LINK_GRAPH_H
#define HPP_GUARD_MEIOS_MODEL_MODEL_DETAIL_LINK_GRAPH_H

#include "meios/records/link.h"

#include <string>
#include <vector>
#include <cstddef>
#include <string_view>
#include <unordered_map>

namespace meios::detail
{

// The map borrows the names from the links. Of links that share a name, the first one counts.
template <typename Scalar>
std::unordered_map<std::string_view, int> link_names(const std::vector<link<Scalar>> &links)
{
    std::unordered_map<std::string_view, int> names;
    names.reserve(links.size());
    for(std::size_t i = 0; i < links.size(); ++i)
        names.emplace(links[i].name, static_cast<int>(i));
    return names;
}

inline int named_link(const std::unordered_map<std::string_view, int> &names, const std::string &name)
{
    const std::unordered_map<std::string_view, int>::const_iterator found = names.find(name);
    return found == names.end() ? -1 : found->second;
}

inline std::vector<std::vector<int>> child_lists(const std::vector<int> &parent_of)
{
    std::vector<std::vector<int>> children(parent_of.size());
    for(std::size_t i = 0; i < parent_of.size(); ++i)
        if(parent_of[i] != -1)
            children[static_cast<std::size_t>(parent_of[i])].push_back(static_cast<int>(i));
    return children;
}

inline std::vector<bool> leads_into_cycle(const std::vector<int> &parent_of)
{
    std::vector<bool> seen(parent_of.size(), false);
    std::vector<bool> cyclic(parent_of.size(), false);
    std::vector<std::size_t> walk;
    for(std::size_t i = 0; i < parent_of.size(); ++i)
    {
        walk.clear();
        int cur = static_cast<int>(i);
        // A link reads as cyclic while the walk is on it, so a walk that meets itself has found a cycle.
        for(; cur != -1 && !seen[static_cast<std::size_t>(cur)]; cur = parent_of[static_cast<std::size_t>(cur)])
        {
            walk.push_back(static_cast<std::size_t>(cur));
            seen[walk.back()]   = true;
            cyclic[walk.back()] = true;
        }
        const bool found = cur != -1 && cyclic[static_cast<std::size_t>(cur)];
        for(const std::size_t passed : walk)
            cyclic[passed] = found;
    }
    return cyclic;
}

}

#endif
