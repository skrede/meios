#ifndef HPP_GUARD_MEIOS_XACRO_VALUE_NODE_ACCESS_H
#define HPP_GUARD_MEIOS_XACRO_VALUE_NODE_ACCESS_H

#include "meios/xacro/detail/value_key.h"
#include "meios/xacro/detail/value_node.h"

#include <vector>
#include <cstddef>
#include <utility>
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
    : m_keys(std::move(keys)), m_items(std::move(items)), m_depth(depth_holding(m_items))
{
}

inline const value *mapping_node::at(std::size_t index) const
{
    return index < m_items.size() ? &m_items[index] : nullptr;
}

inline const value *mapping_node::find(const scalar_key &key) const
{
    for(std::size_t i = 0; i < m_keys.size(); ++i)
        if(m_keys[i] == key)
            return &m_items[i];
    return nullptr;
}

// The key type's own comparison decides which key kinds a text can match.
inline const value *mapping_node::find(std::string_view key) const
{
    for(std::size_t i = 0; i < m_keys.size(); ++i)
        if(m_keys[i] == key)
            return &m_items[i];
    return nullptr;
}

}

}

#endif
