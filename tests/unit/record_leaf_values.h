#ifndef HPP_GUARD_MEIOS_UNIT_RECORD_LEAF_VALUES_H
#define HPP_GUARD_MEIOS_UNIT_RECORD_LEAF_VALUES_H

#include <meios/diagnostic/source_location.h>

#include <map>
#include <array>
#include <limits>
#include <string>
#include <vector>
#include <cstddef>
#include <sstream>
#include <variant>
#include <optional>
#include <type_traits>
#include <unordered_map>

namespace record_leaves
{

enum class leaf_kind
{
    value,
    location,
    // A resolved path.
    file,
    // The text of a mesh's or a texture's reference.
    reference,
    // Text of an extension, which meios hands on without reading it.
    foreign,
};

struct leaf
{
    std::string at;
    leaf_kind kind;
    std::string text;
};

using leaves = std::vector<leaf>;

template<typename T>
    requires(std::is_arithmetic_v<T> || std::is_enum_v<T>)
void add(leaves &out, const std::string &at, const T &item)
{
    std::ostringstream text;
    text.precision(std::numeric_limits<double>::max_digits10);
    if constexpr(std::is_enum_v<T>)
        text << static_cast<std::underlying_type_t<T>>(item);
    else
        text << item;
    out.push_back({at, leaf_kind::value, text.str()});
}

inline void add(leaves &out, const std::string &at, const std::string &item)
{
    out.push_back({at, leaf_kind::value, item});
}

inline void add(leaves &out, const std::string &at, const meios::source_location &item)
{
    out.push_back({at, leaf_kind::location, meios::to_string(item)});
}

inline void add_file(leaves &out, const std::string &at, const std::optional<std::string> &item)
{
    out.push_back({at, item ? leaf_kind::file : leaf_kind::value, item.value_or("absent")});
}

template<typename T>
void add(leaves &out, const std::string &at, const std::optional<T> &item)
{
    if(item)
        return add(out, at, *item);
    out.push_back({at, leaf_kind::value, "absent"});
}

template<typename... T>
void add(leaves &out, const std::string &at, const std::variant<T...> &item)
{
    add(out, at + ".index", item.index());
    std::visit([&out, &at](const auto &held) { add(out, at, held); }, item);
}

template<typename T>
void add(leaves &out, const std::string &at, const std::vector<T> &items)
{
    add(out, at + ".size", items.size());
    for(std::size_t index = 0; index < items.size(); ++index)
        add(out, at + '[' + std::to_string(index) + ']', items[index]);
}

inline void add(leaves &out, const std::string &at, const std::unordered_map<std::string, int> &items)
{
    for(const auto &[name, index] : std::map<std::string, int>(items.begin(), items.end()))
        add(out, at + '[' + name + ']', index);
}

template<typename... T>
void fields(leaves &out, const std::string &at, const std::array<std::string, sizeof...(T)> &names, const T &...members)
{
    std::size_t next = 0;
    (add(out, at + '.' + names[next++], members), ...);
}

}

#endif
