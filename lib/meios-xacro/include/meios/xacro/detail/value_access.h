#ifndef HPP_GUARD_MEIOS_XACRO_VALUE_ACCESS_H
#define HPP_GUARD_MEIOS_XACRO_VALUE_ACCESS_H

#include "meios/xacro/detail/value_key.h"
#include "meios/xacro/detail/value_node.h"

#include "meios/xacro/value.h"

#include <map>
#include <cmath>
#include <memory>
#include <string>
#include <vector>
#include <cstddef>
#include <utility>
#include <optional>
#include <string_view>

namespace meios
{

inline std::optional<value> value::copied(const value *found)
{
    return found == nullptr ? std::nullopt : std::optional<value>(*found);
}

inline std::optional<value> value::make_real(double number)
{
    if(!std::isfinite(number))
        return std::nullopt;
    return value(number);
}

inline value value::make_sequence(std::vector<value> items)
{
    return value(std::make_shared<const detail::sequence_node>(std::move(items)));
}

namespace detail
{

// The place of each entry's key among the distinct ones. Ordered and not hashed: a document could choose keys that collide.
inline std::vector<std::size_t> distinct_places(const std::vector<value::entry> &entries)
{
    std::vector<std::size_t> places;
    std::map<scalar_key::identity, std::size_t> known;
    places.reserve(entries.size());
    for(const value::entry &one : entries)
        places.push_back(known.try_emplace(one.first.dict_identity(), known.size()).first->second);
    return places;
}

}

// A repeated key keeps its first position and its last value, which is what a Python
// dict holds for the same authored mapping.
inline value value::make_mapping(std::vector<entry> entries)
{
    const std::vector<std::size_t> places = detail::distinct_places(entries);
    std::vector<detail::scalar_key> keys;
    std::vector<value> items;
    for(std::size_t at = 0; at < entries.size(); ++at)
    {
        if(places[at] < keys.size())
        {
            items[places[at]] = std::move(entries[at].second);
            continue;
        }
        keys.push_back(std::move(entries[at].first));
        items.push_back(std::move(entries[at].second));
    }
    return value(std::make_shared<const detail::mapping_node>(std::move(keys), std::move(items)));
}

inline value value::make_keys_view(std::vector<value> keys)
{
    value view       = make_sequence(std::move(keys));
    view.m_keys_view = true;
    return view;
}

inline value value::make_kept_source(std::string text)
{
    value kept(std::move(text));
    kept.m_kept_source = true;
    return kept;
}

inline value value::with_yaml_origin() const
{
    value marked(*this);
    marked.m_from_yaml = true;
    return marked;
}

inline value value::without_yaml_origin() const
{
    value cleared(*this);
    cleared.m_from_yaml = false;
    return cleared;
}

inline std::size_t value::size() const
{
    if(const detail::sequence_node *items = node_or_null<detail::sequence_node>())
        return items->size();
    if(const detail::mapping_node *table = node_or_null<detail::mapping_node>())
        return table->size();
    return 0;
}

inline std::size_t value::depth() const
{
    if(const detail::sequence_node *items = node_or_null<detail::sequence_node>())
        return items->depth();
    if(const detail::mapping_node *table = node_or_null<detail::mapping_node>())
        return table->depth();
    return 0;
}

inline std::optional<value> value::at(std::size_t index) const
{
    if(const detail::sequence_node *items = node_or_null<detail::sequence_node>())
        return copied(items->at(index));
    if(const detail::mapping_node *table = node_or_null<detail::mapping_node>())
        return copied(table->at(index));
    return std::nullopt;
}

inline std::optional<value> value::at(std::string_view key) const
{
    const detail::mapping_node *table = node_or_null<detail::mapping_node>();
    return table == nullptr ? std::nullopt : copied(table->find(key));
}

inline std::optional<value> value::at(const detail::scalar_key &key) const
{
    const detail::mapping_node *table = node_or_null<detail::mapping_node>();
    return table == nullptr ? std::nullopt : copied(table->find(key));
}

inline std::optional<detail::scalar_key> value::key_at(std::size_t index) const
{
    const detail::mapping_node *table = node_or_null<detail::mapping_node>();
    const detail::scalar_key *key = table == nullptr ? nullptr : table->key_at(index);
    return key == nullptr ? std::nullopt : std::optional<detail::scalar_key>(*key);
}

inline bool value::operator==(const value &other) const
{
    if(kind() != other.kind() || m_from_yaml != other.m_from_yaml || m_keys_view != other.m_keys_view)
        return false;
    if(kind() != value_kind::sequence && kind() != value_kind::mapping)
        return m_data == other.m_data;
    if(size() != other.size())
        return false;
    for(std::size_t i = 0; i < size(); ++i)
        if(key_at(i) != other.key_at(i) || at(i) != other.at(i))
            return false;
    return true;
}

}

#endif
