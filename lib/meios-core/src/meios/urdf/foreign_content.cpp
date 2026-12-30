#include "urdf_detail.h"
#include "capture_detail.h"

#include "meios/detail/prefixed_name.h"
#include "meios/detail/xml_namespace.h"

#include "meios/diagnostic/level.h"
#include "meios/diagnostic/log_sink.h"
#include "meios/diagnostic/diagnostic_code.h"
#include "meios/diagnostic/source_location.h"

#include <pugixml.hpp>

#include <string>
#include <algorithm>
#include <filesystem>
#include <string_view>

namespace meios::detail
{

namespace
{

constexpr std::string_view extension_blocks[] = {"gazebo", "ros2_control", "transmission", "sensor"};

child_class child_class_of(prefixed_kind kind)
{
    switch(kind)
    {
        case prefixed_kind::foreign:   return child_class::foreign;
        case prefixed_kind::xacro:     return child_class::xacro;
        case prefixed_kind::unbound:   return child_class::unbound;
        case prefixed_kind::malformed: return child_class::malformed;
    }
    return child_class::malformed;
}

attribute_class attribute_class_of(prefixed_kind kind)
{
    switch(kind)
    {
        case prefixed_kind::foreign:   return attribute_class::foreign;
        case prefixed_kind::xacro:     return attribute_class::xacro;
        case prefixed_kind::unbound:   return attribute_class::unbound;
        case prefixed_kind::malformed: return attribute_class::malformed;
    }
    return attribute_class::malformed;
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

bool is_extension_block(std::string_view name)
{
    return std::ranges::find(extension_blocks, name) != std::ranges::end(extension_blocks);
}

child_class classify_child(pugi::xml_node parent, pugi::xml_node child, scope_cursor &scopes)
{
    const std::string_view name = child.name();
    if(vocabulary_governs(parent.name(), name))
        return child_class::standard;
    if(name.find(':') != std::string_view::npos)
        return child_class_of(classify_prefixed_element(child, scopes.at(parent)));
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
    return attribute_class_of(classify_prefixed_attribute(qname, scopes.at(element)));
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

void check_declarations(pugi::xml_node element, const line_index &lines, const std::filesystem::path &file, parse_context &ctx)
{
    std::string owner;
    source_location at;
    const auto warn = [&](diagnostic_code code, const std::string &what, const std::string &rule)
    {
        if(owner.empty())
        {
            owner = named(element);
            at    = node_location(element, lines, file);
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
