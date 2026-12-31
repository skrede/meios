#ifndef HPP_GUARD_MEIOS_XACRO_VALUE_NODE_H
#define HPP_GUARD_MEIOS_XACRO_VALUE_NODE_H

#include "meios/xacro/detail/value_key.h"

#include <vector>
#include <cstddef>
#include <optional>
#include <string_view>

namespace meios
{

class value;

namespace detail
{

// A container is destroyed recursively, where nothing can refuse, and this many levels of it leave more than half of a
// 512 KiB stack in an unoptimized build. No node enforces it: the built-in evaluator and each reader of an auxiliary
// document refuse a container past it.
inline constexpr std::size_t container_depth_bound = 128;

// Elements are a vector of the incomplete value, with mapping keys in a vector beside it, as only the container itself
// is sanctioned for an incomplete type; no node has a mutator. Members indexing the vector live in value_node_access.h,
// since libc++ rejects that indexing at an inline body's closing brace.
class sequence_node
{
public:
    explicit sequence_node(std::vector<value> items);

    std::size_t size() const;

    std::size_t depth() const { return m_depth; }

    const value *at(std::size_t index) const;

private:
    std::vector<value> m_items;
    std::size_t m_depth;
};

class mapping_node
{
public:
    mapping_node(std::vector<scalar_key> keys, std::vector<value> items);

    std::size_t size() const { return m_keys.size(); }

    std::size_t depth() const { return m_depth; }

    const value *at(std::size_t index) const;

    const scalar_key *key_at(std::size_t index) const
    {
        return index < m_keys.size() ? &m_keys[index] : nullptr;
    }

    const value *find(const scalar_key &key) const;
    const value *find(std::string_view key) const;

private:
    std::vector<scalar_key> m_keys;
    std::vector<value> m_items;
    std::size_t m_depth;
    // The places of the keys, sorted by the identity of the key at each. Ordered and not hashed: a document could choose keys
    // that collide.
    std::vector<std::size_t> m_sorted;

    // The place of the first key that is not below this one.
    std::optional<std::size_t> place_of(const scalar_key::identity &key) const;
};

}

}

#endif
