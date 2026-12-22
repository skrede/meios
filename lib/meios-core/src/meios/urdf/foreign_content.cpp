#include "urdf_detail.h"
#include "capture_detail.h"

#include "meios/detail/xacro_names.h"
#include "meios/detail/xml_namespace.h"

#include <pugixml.hpp>

#include <vector>
#include <cstddef>
#include <algorithm>
#include <string_view>

namespace meios::detail
{

namespace
{

constexpr std::string_view extension_blocks[] = {"gazebo", "ros2_control", "transmission", "sensor"};

child_class classify_prefixed(pugi::xml_node child, namespace_scope &scope)
{
    std::vector<declaration_report> faults;
    expanded_name name;
    const std::size_t mark = scope.enter(child, true, faults);
    const name_fault fault = scope.element_name(child.name(), name);
    scope.leave(mark);
    if(fault != name_fault::none)
        return fault == name_fault::unbound ? child_class::unbound : child_class::malformed;
    return xacro_namespace_uri(name.ns) ? child_class::xacro : child_class::foreign;
}

}

namespace_scope &scope_cursor::at(pugi::xml_node host)
{
    std::vector<pugi::xml_node> chain;
    for(pugi::xml_node at = host; at.type() == pugi::node_element; at = at.parent())
        chain.insert(chain.begin(), at);
    const auto same = [](const level &one, pugi::xml_node other) { return one.element == other; };
    const auto left = std::mismatch(m_open.begin(), m_open.end(), chain.begin(), chain.end(), same).first;
    if(left != m_open.end())
        m_scope.leave(left->mark);
    m_open.erase(left, m_open.end());
    std::vector<declaration_report> faults;
    for(std::size_t next = m_open.size(); next < chain.size(); ++next)
        m_open.push_back({chain[next], m_scope.enter(chain[next], false, faults)});
    return m_scope;
}

bool is_extension_block(std::string_view name)
{
    return std::ranges::find(extension_blocks, name) != std::ranges::end(extension_blocks);
}

child_class classify_child(pugi::xml_node parent, pugi::xml_node child, scope_cursor &scopes)
{
    const std::string_view name = child.name();
    if(vocabulary_governs(parent.name(), name))
        return child_class::standard;
    if(xacro_qualified(name))
        return child_class::xacro;
    if(name.find(':') != std::string_view::npos)
        return classify_prefixed(child, scopes.at(parent));
    return is_extension_block(name) ? child_class::block : child_class::unknown;
}

}
