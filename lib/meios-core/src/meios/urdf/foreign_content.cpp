#include "urdf_detail.h"
#include "capture_detail.h"

#include "meios/detail/xacro_names.h"
#include "meios/detail/xml_namespace.h"

#include "meios/diagnostic/level.h"
#include "meios/diagnostic/log_sink.h"
#include "meios/diagnostic/diagnostic_code.h"
#include "meios/diagnostic/source_location.h"

#include <pugixml.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <algorithm>
#include <filesystem>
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

std::string named(pugi::xml_node element)
{
    std::string out = element.name();
    if(pugi::xml_attribute name = element.attribute("name"))
        out += " name='" + std::string(name.value()) + '\'';
    return out;
}

const char *name_reason(bool unbound)
{
    return unbound ? ": its prefix is not bound to a namespace" : ": it is not a well-formed qualified name";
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

attribute_class classify_attribute(pugi::xml_node element, pugi::xml_attribute attr, scope_cursor &scopes)
{
    const std::string_view qname = attr.name();
    if(is_declaration(qname))
        return attribute_class::declaration;
    if(vocabulary_names(element.name(), qname))
        return attribute_class::standard;
    if(qname.find(':') == std::string_view::npos)
        return attribute_class::unknown;
    if(xacro_qualified(qname))
        return attribute_class::xacro;
    expanded_name name;
    const name_fault fault = scopes.at(element).attribute_name(qname, name);
    if(fault != name_fault::none)
        return fault == name_fault::unbound ? attribute_class::unbound : attribute_class::malformed;
    return xacro_namespace_uri(name.ns) ? attribute_class::xacro : attribute_class::foreign;
}

std::string drop_message(pugi::xml_node parent, pugi::xml_node child, child_class kind)
{
    const std::string what = kind == child_class::xacro ? "unexpanded xacro " : kind == child_class::unknown ? "unrecognized " : "";
    const std::string base = "dropping " + what + "element <" + named(child) + "> under <" + parent.name() + '>';
    if(kind == child_class::unbound || kind == child_class::malformed)
        return base + name_reason(kind == child_class::unbound);
    return base;
}

std::string drop_message(pugi::xml_node element, pugi::xml_attribute attr, attribute_class kind)
{
    const std::string what = kind == attribute_class::xacro ? "unexpanded xacro " : kind == attribute_class::unknown ? "unrecognized " : "";
    const std::string base = "dropping " + what + "attribute '" + attr.name() + "' on <" + element.name() + '>';
    if(kind == attribute_class::unbound || kind == attribute_class::malformed)
        return base + name_reason(kind == attribute_class::unbound);
    return base;
}

void check_declarations(pugi::xml_node element, std::string_view text, const std::filesystem::path &file, parse_context &ctx)
{
    std::string owner;
    source_location at;
    const auto warn = [&](diagnostic_code code, const std::string &what, const std::string &rule)
    {
        if(owner.empty())
        {
            owner = named(element);
            at    = node_location(element, text, file);
        }
        ctx.log.log(level::warn, code, at, "ignoring " + what + " on <" + owner + ">: " + rule);
    };
    for(pugi::xml_attribute attr : element.attributes())
    {
        const std::string name = attr.name();
        if(!is_declaration(name))
            continue;
        const std::string uri = attr.value();
        if(name == "xmlns" && !uri.empty())
            warn(diagnostic_code::extension_ignored, "default namespace \"" + uri + '"', "URDF elements are in no namespace");
        if(const declaration_fault fault = classify_declaration(name, uri); fault != declaration_fault::none)
            warn(diagnostic_code::unbound_prefix, "declaration '" + name + '\'', std::string(declaration_rule(fault)));
    }
}

}
