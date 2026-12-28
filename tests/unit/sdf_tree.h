#ifndef HPP_GUARD_MEIOS_UNIT_SDF_TREE_H
#define HPP_GUARD_MEIOS_UNIT_SDF_TREE_H

#include <meios/model.h>

#include <string>
#include <vector>
#include <cstddef>
#include <optional>
#include <algorithm>
#include <string_view>

namespace
{

inline std::string expanded(const std::string &ns, const std::string &local)
{
    return ns.empty() ? local : '{' + ns + '}' + local;
}

// Written as `{ns}local {ns}attribute='value' "text" (child) (child)`, so a comparison holds that nothing else is there.
template<typename Node>
std::string written(const Node &node)
{
    std::string out = expanded(node.ns, node.local);
    for(const meios::extension_attribute &attr : node.attributes)
        out += ' ' + expanded(attr.ns, attr.local) + "='" + attr.value + '\'';
    if(!node.text.empty())
        out += " \"" + node.text + '"';
    for(const meios::extension_node &child : node.children)
        out += " (" + written(child) + ')';
    return out;
}

// The first node of each name along a path such as `imu/angular_velocity`.
inline std::optional<meios::extension_node> node_at(const meios::extension &item, std::string_view path)
{
    std::optional<meios::extension_node> found;
    std::vector<meios::extension_node> level = item.children;
    while(!path.empty())
    {
        const std::size_t cut = path.find('/');
        const auto next       = std::ranges::find(level, std::string(path.substr(0, cut)), &meios::extension_node::local);
        if(next == level.end())
            return std::nullopt;
        found = *next;
        level = found->children;
        path  = cut == std::string_view::npos ? std::string_view() : path.substr(cut + 1);
    }
    return found;
}

// Line and column, as `2:14`.
inline std::string spot(const meios::source_location &loc)
{
    return std::to_string(loc.line) + ':' + std::to_string(loc.column);
}

inline std::string spot(const std::string &text, std::string_view marker)
{
    const std::string before = text.substr(0, text.find(marker));
    const std::size_t start  = before.find_last_of('\n');
    return std::to_string(std::ranges::count(before, '\n') + 1) + ':' + std::to_string(before.size() - (start == std::string::npos ? 0 : start + 1) + 1);
}

inline std::string nested(const std::string &tag, std::size_t depth)
{
    std::string text;
    for(std::size_t at = 0; at < depth; ++at)
        text += '<' + tag + '>';
    for(std::size_t at = 0; at < depth; ++at)
        text += "</" + tag + '>';
    return text;
}

}

#endif
