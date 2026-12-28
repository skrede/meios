#include "xacro_names.h"
#include "foreign_capture.h"
#include "attr_value_replay.h"

#include "meios/xacro/xml_name.h"

#include "meios/diagnostic/level.h"
#include "meios/diagnostic/diagnostic_code.h"

#include <pugixml.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <utility>
#include <optional>
#include <string_view>

namespace meios::detail
{

namespace
{

enum class part
{
    element,
    attribute
};

// The literal xacro prefix is tested before any binding lookup, so an unbound one is xacro content, not an unbound name.
std::optional<expanded_name> resolved(const namespace_scope &scope, const capture_input &in, std::string_view qname, part what, const std::string &subject, const source_location &loc)
{
    expanded_name name;
    const bool literal     = xacro_qualified(qname);
    const name_fault fault = literal ? name_fault::none : what == part::element ? scope.element_name(qname, name) : scope.attribute_name(qname, name);
    if(literal || (fault == name_fault::none && xacro_namespace_uri(name.ns)))
        in.log.log(level::warn, what == part::element ? diagnostic_code::unknown_element : diagnostic_code::unknown_attribute, loc, "dropping xacro " + subject);
    else if(fault != name_fault::none)
        in.log.log(level::warn, diagnostic_code::unbound_prefix, loc,
                   "dropping " + subject + (fault == name_fault::unbound ? ": its prefix is not bound to a namespace" : ": it is not a well-formed qualified name"));
    else
        return name;
    return std::nullopt;
}

void copy_attributes(const namespace_scope &scope, const capture_input &in, pugi::xml_node element, extension_node &out)
{
    const std::vector<source_location> places = attribute_locations(in, element);
    std::size_t index                         = 0;
    for(pugi::xml_attribute attr : element.attributes())
    {
        const std::string_view qname = attr.name();
        if(!is_declaration(qname))
        {
            const source_location &loc         = places[index];
            const std::string subject          = "attribute '" + std::string(qname) + "' on <" + element.name() + '>';
            std::optional<expanded_name> named = resolved(scope, in, qname, part::attribute, subject, loc);
            if(named)
                out.attributes.push_back({std::move(named->ns), std::move(named->local), attr.value(), loc});
        }
        ++index;
    }
}

void report_declarations(const capture_input &in, pugi::xml_node element, const std::vector<declaration_report> &faults, const source_location &loc)
{
    for(const declaration_report &fault : faults)
        in.log.log(level::warn, diagnostic_code::unbound_prefix, loc,
                   "ignoring declaration '" + std::string(fault.declaration.name()) + "' on <" + element.name() + ">: " + std::string(declaration_rule(fault.fault)));
}

}

std::string element_text(pugi::xml_node element)
{
    std::string text;
    for(pugi::xml_node child : element.children())
        if(child.type() == pugi::node_pcdata || child.type() == pugi::node_cdata)
            text += child.value();
    return std::string(trim_xml_space(text));
}

std::vector<source_location> attribute_locations(const capture_input &in, pugi::xml_node host)
{
    const std::ptrdiff_t tag = host.offset_debug();
    std::vector<value_span> values;
    if(tag >= 0 && static_cast<std::size_t>(tag) < in.text.size())
        values = attr_value_spans(in.text, static_cast<std::size_t>(tag));
    std::vector<source_location> out;
    for(pugi::xml_attribute attr = host.first_attribute(); attr; attr = attr.next_attribute())
        out.push_back(in.lines.locate(out.size() < values.size() ? static_cast<std::ptrdiff_t>(values[out.size()].start) : tag, in.file));
    return out;
}

std::optional<std::size_t> capture_element(pugi::xml_node element, namespace_scope &scope, const capture_input &in, extension_node &out)
{
    std::vector<declaration_report> faults;
    const std::size_t mark    = scope.enter(element, true, faults);
    const source_location loc = in.lines.locate(element.offset_debug(), in.file);
    report_declarations(in, element, faults, loc);
    std::optional<expanded_name> named = resolved(scope, in, element.name(), part::element, "element <" + std::string(element.name()) + '>', loc);
    if(!named)
    {
        scope.leave(mark);
        return std::nullopt;
    }
    out = extension_node{std::move(named->ns), std::move(named->local), {}, {}, element_text(element), loc};
    copy_attributes(scope, in, element, out);
    return mark;
}

}
