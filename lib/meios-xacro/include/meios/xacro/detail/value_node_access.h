#ifndef HPP_GUARD_MEIOS_XACRO_VALUE_NODE_ACCESS_H
#define HPP_GUARD_MEIOS_XACRO_VALUE_NODE_ACCESS_H

#include "meios/xacro/detail/value_key.h"
#include "meios/xacro/detail/value_node.h"

#include <vector>
#include <cstddef>
#include <numeric>
#include <utility>
#include <optional>
#include <algorithm>
#include <string_view>

namespace meios
{

namespace detail
{

inline std::size_t depth_holding(const std::vector<value> &items)
{
    std::size_t deepest = 0;
    for(const value &item : items)
        deepest = std::max(deepest, item.depth());
    return deepest + 1;
}

inline sequence_node::sequence_node(std::vector<value> items)
    : m_items(std::move(items)), m_depth(depth_holding(m_items))
{
}

inline std::size_t sequence_node::size() const
{
    return m_items.size();
}

inline const value *sequence_node::at(std::size_t index) const
{
    return index < m_items.size() ? &m_items[index] : nullptr;
}

inline mapping_node::mapping_node(std::vector<scalar_key> keys, std::vector<value> items)
    : m_keys(std::move(keys)), m_items(std::move(items)), m_depth(depth_holding(m_items)), m_sorted(m_keys.size())
{
    std::iota(m_sorted.begin(), m_sorted.end(), std::size_t{0});
    std::sort(m_sorted.begin(), m_sorted.end(), [this](std::size_t one, std::size_t other) { return m_keys[one].dict_identity() < m_keys[other].dict_identity(); });
}

inline const value *mapping_node::at(std::size_t index) const
{
    return index < m_items.size() ? &m_items[index] : nullptr;
}

inline std::optional<std::size_t> mapping_node::place_of(const scalar_key::identity &key) const
{
    const auto below = [this](std::size_t place, const scalar_key::identity &sought) { return m_keys[place].dict_identity() < sought; };
    const auto found = std::lower_bound(m_sorted.begin(), m_sorted.end(), key, below);
    return found == m_sorted.end() ? std::nullopt : std::optional<std::size_t>(*found);
}

// Compares once more, since a NaN has one identity and yet equals no key.
inline const value *mapping_node::find(const scalar_key &key) const
{
    const std::optional<std::size_t> place = place_of(key.dict_identity());
    return place && m_keys[*place] == key ? &m_items[*place] : nullptr;
}

inline const value *mapping_node::find(std::string_view key) const
{
    const std::optional<std::size_t> place = place_of(key);
    return place && m_keys[*place] == key ? &m_items[*place] : nullptr;
}

}

}

#endif
