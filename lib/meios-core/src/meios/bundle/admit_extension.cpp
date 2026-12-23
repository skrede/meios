#include "extension_detail.h"

#include "meios/records/extension.h"

#include "meios/detail/xacro_names.h"
#include "meios/detail/xml_namespace.h"
#include "meios/detail/foreign_capture.h"

#include "meios/xacro/xml_name.h"

#include <set>
#include <array>
#include <string>
#include <vector>
#include <cstddef>
#include <utility>
#include <optional>
#include <algorithm>
#include <functional>
#include <string_view>

namespace meios::detail
{

namespace
{

using fault = std::optional<std::string>;

using level_frame = std::pair<std::reference_wrapper<const extension_node>, std::size_t>;

bool unprefixed_block(std::string_view local)
{
    static constexpr std::array<std::string_view, 4> blocks{"gazebo", "ros2_control", "transmission", "sensor"};
    return std::ranges::find(blocks, local) != blocks.end();
}

// A name the reader would resolve differently, or not at all, on reading the written file back.
fault name_fault(std::string_view uri, std::string_view local)
{
    if(!is_ncname(local))
        return "'" + std::string(local) + "' is not an XML name";
    if(uri == xmlns_namespace_uri)
        return std::string("the namespace '") + std::string(xmlns_namespace_uri) + "' is reserved for declarations";
    if(xacro_namespace_uri(uri))
        return "the namespace '" + std::string(uri) + "' would be read back as xacro";
    return std::nullopt;
}

fault attributes_fault(const std::vector<extension_attribute> &attributes)
{
    std::set<std::pair<std::string_view, std::string_view>> seen;
    for(const extension_attribute &attr : attributes)
    {
        if(fault reason = name_fault(attr.ns, attr.local))
            return reason;
        if(attr.ns.empty() && attr.local == "xmlns")
            return std::string("an attribute 'xmlns' without a namespace would be read back as a declaration");
        if(!seen.emplace(attr.ns, attr.local).second)
            return "two attributes '" + attr.local + "' in '" + attr.ns + "' on one element";
    }
    return std::nullopt;
}

fault content_fault(const std::vector<extension_attribute> &attributes, std::string_view text)
{
    if(trim_xml_space(text).size() != text.size())
        return std::string("its text begins or ends with white space, which a load removes");
    return attributes_fault(attributes);
}

fault node_fault(const extension_node &node)
{
    fault reason = name_fault(node.ns, node.local);
    return reason ? reason : content_fault(node.attributes, node.text);
}

fault tree_fault(const std::vector<extension_node> &children)
{
    std::vector<level_frame> open;
    for(const extension_node &child : children)
        open.emplace_back(child, 2);
    while(!open.empty())
    {
        const auto [node, depth] = open.back();
        open.pop_back();
        if(depth > max_capture_depth)
            return "the tree is deeper than " + std::to_string(max_capture_depth) + " levels";
        if(fault reason = node_fault(node))
            return reason;
        for(const extension_node &child : node.get().children)
            open.emplace_back(child, depth + 1);
    }
    return std::nullopt;
}

fault root_fault(const extension &item)
{
    if(item.kind == extension_kind::attribute && item.ns.empty())
        return std::string("an attribute extension without a namespace would be read back as URDF");
    if(item.kind == extension_kind::element && item.ns.empty() && !unprefixed_block(item.local))
        return std::string("an element without a namespace must be <gazebo>, <ros2_control>, <transmission> or <sensor>");
    return name_fault(item.ns, item.local);
}

}

std::optional<std::string> extension_fault(const extension &item)
{
    if(fault reason = root_fault(item))
        return reason;
    if(item.kind == extension_kind::attribute)
    {
        if(item.attributes.empty() && item.children.empty())
            return std::nullopt;
        return std::string("an attribute extension holds neither attributes nor children");
    }
    fault reason = content_fault(item.attributes, item.text);
    return reason ? reason : tree_fault(item.children);
}

}
