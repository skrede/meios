#include "classify.h"

#include "meios/xacro/xml_name.h"

#include "meios/detail/prefixed_name.h"
#include "meios/detail/xml_namespace.h"

#include <pugixml.hpp>

#include <string_view>

namespace meios::detail
{

namespace
{

sdf_class sdf_class_of(prefixed_kind kind)
{
    switch(kind)
    {
        case prefixed_kind::foreign:
            return sdf_class::foreign;
        case prefixed_kind::xacro:
            return sdf_class::xacro;
        case prefixed_kind::unbound:
            return sdf_class::unbound;
        case prefixed_kind::malformed:
            return sdf_class::malformed;
    }
    return sdf_class::malformed;
}

sdf_attribute_class sdf_attribute_class_of(prefixed_kind kind)
{
    switch(kind)
    {
        case prefixed_kind::foreign:
            return sdf_attribute_class::foreign;
        case prefixed_kind::xacro:
            return sdf_attribute_class::xacro;
        case prefixed_kind::unbound:
            return sdf_attribute_class::unbound;
        case prefixed_kind::malformed:
            return sdf_attribute_class::malformed;
    }
    return sdf_attribute_class::malformed;
}

bool prefixed(std::string_view qname)
{
    return qname.find(':') != std::string_view::npos;
}

// Among the types the walk lets through. A word that is no type refuses the document later.
bool has_no_axis(pugi::xml_node joint)
{
    const std::string_view type = trim_xml_space(joint.attribute("type").value());
    return type == "fixed" || type == "ball";
}

sdf_class unlisted_in_tree(pugi::xml_node child, scope_cursor &scopes)
{
    const sdf_class kind = sdf_class_of(classify_prefixed_element(child, scopes.at(child.parent())));
    return kind == sdf_class::foreign ? sdf_class::unknown : kind;
}

}

sdf_class classify_sdf_child(const sdf_element &parent, pugi::xml_node child, bool delivered, scope_cursor &scopes)
{
    const std::string_view name = child.name();
    if(prefixed(name))
        return sdf_class_of(classify_prefixed_element(child, scopes.at(child.parent())));
    if(name == "plugin")
        return sdf_class::plugin;
    // Asked before the table, since an include stands for a model even where the table does not list it.
    if(!delivered && sdf_refuses(child.parent().name(), child))
        return sdf_class::refused;
    if(find_sdf_child(parent, name) == nullptr)
        return delivered ? unlisted_in_tree(child, scopes) : sdf_class::unknown;
    if(name == "sensor")
        return sdf_class::sensor;
    if(name == "axis" && has_no_axis(child.parent()))
        return sdf_class::unread;
    return sdf_reads(child.parent().name(), name) ? sdf_class::read : sdf_class::unread;
}

sdf_attribute_class classify_sdf_attribute(const sdf_element &row, pugi::xml_node element, pugi::xml_attribute attr, bool delivered, scope_cursor &scopes)
{
    const std::string_view name = attr.name();
    if(is_declaration(name))
        return sdf_attribute_class::declaration;
    if(prefixed(name))
        return sdf_attribute_class_of(classify_prefixed_attribute(name, scopes.at(element)));
    const sdf_attribute *known = find_sdf_attribute(row, name);
    if(known == nullptr)
        return delivered && !is_ncname(name) ? sdf_attribute_class::malformed : sdf_attribute_class::unknown;
    if(sdf_reads_attribute(element.name(), name) || writes_sdf_default(known->kind, known->fallback, attr.value()))
        return sdf_attribute_class::read;
    return sdf_attribute_class::unread;
}

}
