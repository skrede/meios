#include "xml_namespace.h"

#include "meios/xacro/xml_name.h"

#include <pugixml.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <optional>
#include <string_view>

namespace meios::detail
{

namespace
{

struct qname_parts
{
    std::string_view prefix;
    std::string_view local;
    bool prefixed;
};

std::optional<qname_parts> split_qname(std::string_view qname)
{
    const std::size_t colon = qname.find(':');
    if(colon == std::string_view::npos)
        return is_ncname(qname) ? std::optional<qname_parts>(qname_parts{{}, qname, false}) : std::nullopt;
    const qname_parts parts{qname.substr(0, colon), qname.substr(colon + 1), true};
    if(!is_ncname(parts.prefix) || !is_ncname(parts.local) || parts.prefix == "xmlns")
        return std::nullopt;
    return parts;
}

}

bool is_ncname(std::string_view part)
{
    return part.find(':') == std::string_view::npos && is_xml_name(part);
}

std::size_t namespace_scope::enter(pugi::xml_node element, bool defaults_apply, std::vector<declaration_report> &faults)
{
    const std::size_t mark = m_bindings.size();
    for(pugi::xml_attribute attr : element.attributes())
    {
        const std::string_view name = attr.name();
        const bool is_default       = name == "xmlns";
        if(!is_declaration(name) || (is_default && !defaults_apply))
            continue;
        const declaration_fault fault = classify_declaration(name, attr.value());
        if(fault != declaration_fault::none)
            faults.push_back({attr, fault});
        if(fault == declaration_fault::malformed)
            continue;
        m_bindings.push_back({std::string(name.substr(is_default ? 5 : 6)), attr.value(), fault == declaration_fault::none});
        m_innermost[m_bindings.back().prefix].push_back(m_bindings.size() - 1);
    }
    return mark;
}

void namespace_scope::leave(std::size_t mark)
{
    for(; m_bindings.size() > mark; m_bindings.pop_back())
    {
        const auto declared = m_innermost.find(m_bindings.back().prefix);
        declared->second.pop_back();
        if(declared->second.empty())
            m_innermost.erase(declared);
    }
}

name_fault namespace_scope::element_name(std::string_view qname, expanded_name &out) const
{
    const std::optional<qname_parts> parts = split_qname(qname);
    if(!parts)
        return name_fault::malformed;
    out.local = parts->local;
    return resolve(parts->prefix, out.ns);
}

name_fault namespace_scope::attribute_name(std::string_view qname, expanded_name &out) const
{
    const std::optional<qname_parts> parts = split_qname(qname);
    if(!parts)
        return name_fault::malformed;
    out.local = parts->local;
    if(parts->prefixed)
        return resolve(parts->prefix, out.ns);
    out.ns.clear();
    return name_fault::none;
}

name_fault namespace_scope::resolve(std::string_view prefix, std::string &uri) const
{
    if(const auto declared = m_innermost.find(prefix); declared != m_innermost.end())
    {
        const binding &bound = m_bindings[declared->second.back()];
        uri                  = bound.uri;
        return bound.valid ? name_fault::none : name_fault::unbound;
    }
    uri = prefix == "xml" ? xml_namespace_uri : std::string_view();
    return prefix.empty() || prefix == "xml" ? name_fault::none : name_fault::unbound;
}

namespace_scope scope_above(pugi::xml_node element, pugi::xml_node captured_root)
{
    std::vector<pugi::xml_node> ancestors;
    for(pugi::xml_node at = element.parent(); at.type() == pugi::node_element; at = at.parent())
        ancestors.push_back(at);
    namespace_scope scope;
    std::vector<declaration_report> discarded;
    bool below_root = false;
    for(auto at = ancestors.rbegin(); at != ancestors.rend(); ++at)
    {
        below_root = below_root || *at == captured_root;
        scope.enter(*at, below_root, discarded);
    }
    return scope;
}

}
