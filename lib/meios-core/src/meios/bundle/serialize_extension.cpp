#include "writer_detail.h"
#include "extension_detail.h"

#include "meios/records/extension.h"

#include "meios/detail/xml_namespace.h"

#include <pugixml.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <utility>
#include <functional>
#include <string_view>

namespace meios::detail
{

namespace
{

using frame = std::pair<std::reference_wrapper<const extension_node>, pugi::xml_node>;

void assign_one(std::string_view uri, prefix_map &prefixes)
{
    if(!uri.empty() && uri != xml_namespace_uri && !prefixes.contains(uri))
        prefixes.emplace(std::string(uri), prefixes.size());
}

void assign_attributes(const std::vector<extension_attribute> &attributes, prefix_map &prefixes)
{
    for(const extension_attribute &attr : attributes)
        assign_one(attr.ns, prefixes);
}

std::string qualified(std::string_view uri, std::string_view local, const prefix_map &prefixes)
{
    if(uri.empty())
        return std::string(local);
    if(uri == xml_namespace_uri)
        return "xml:" + std::string(local);
    const auto at            = prefixes.find(uri);
    const std::string number = at == prefixes.end() ? std::string() : std::to_string(at->second);
    return "ns" + number + ':' + std::string(local);
}

template<typename Node>
pugi::xml_node append_element(pugi::xml_node parent, const Node &node, const prefix_map &prefixes)
{
    pugi::xml_node element = parent.append_child(qualified(node.ns, node.local, prefixes).c_str());
    for(const extension_attribute &attr : node.attributes)
        set_record_text(element.append_attribute(qualified(attr.ns, attr.local, prefixes).c_str()), attr.value);
    if(!node.text.empty())
        set_record_text(element.append_child(pugi::node_pcdata), node.text);
    return element;
}

void push_children(std::vector<frame> &open, const std::vector<extension_node> &children, pugi::xml_node parent)
{
    for(auto child = children.rbegin(); child != children.rend(); ++child)
        open.emplace_back(*child, parent);
}

}

void assign_prefixes(const extension &item, prefix_map &prefixes)
{
    assign_one(item.ns, prefixes);
    if(item.kind == extension_kind::attribute)
        return;
    assign_attributes(item.attributes, prefixes);
    std::vector<std::reference_wrapper<const extension_node>> open(item.children.rbegin(), item.children.rend());
    while(!open.empty())
    {
        const extension_node &node = open.back();
        open.pop_back();
        assign_one(node.ns, prefixes);
        assign_attributes(node.attributes, prefixes);
        open.insert(open.end(), node.children.rbegin(), node.children.rend());
    }
}

void declare_prefixes(pugi::xml_node robot, const prefix_map &prefixes)
{
    std::vector<std::string_view> ordered(prefixes.size());
    for(const auto &[uri, number] : prefixes)
        ordered[number] = uri;
    for(std::size_t number = 0; number < ordered.size(); ++number)
        set_record_text(robot.append_attribute(("xmlns:ns" + std::to_string(number)).c_str()), ordered[number]);
}

// Pre-order with an explicit stack, children pushed in reverse, so siblings are appended in order and depth costs no
// call stack.
void append_extension(pugi::xml_node host, const extension &item, const prefix_map &prefixes)
{
    if(item.kind == extension_kind::attribute)
    {
        set_record_text(host.append_attribute(qualified(item.ns, item.local, prefixes).c_str()), item.text);
        return;
    }
    std::vector<frame> open;
    push_children(open, item.children, append_element(host, item, prefixes));
    while(!open.empty())
    {
        const auto [node, parent] = open.back();
        open.pop_back();
        push_children(open, node.get().children, append_element(parent, node.get(), prefixes));
    }
}

std::string describe_extension(const extension &item)
{
    const std::string name = item.kind == extension_kind::attribute ? "attribute '" + item.local + "'" : "<" + item.local + ">";
    return item.ns.empty() ? name : name + " in '" + item.ns + "'";
}

}
