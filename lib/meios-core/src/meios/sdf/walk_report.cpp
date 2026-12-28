#include "walk.h"

#include "meios/detail/foreign_capture.h"

#include "meios/diagnostic/level.h"
#include "meios/diagnostic/log_sink.h"
#include "meios/diagnostic/diagnostic_code.h"
#include "meios/diagnostic/source_location.h"

#include <pugixml.hpp>

#include <string>
#include <vector>

namespace meios::detail
{

namespace
{

constexpr const char *not_modeled     = " is valid SDF this reader does not model";
constexpr const char *as_extension    = ", and is delivered as an extension";
constexpr const char *kept_as_written = " is delivered as written";
constexpr const char *unbound_reason  = ": its prefix is not bound to a namespace";
constexpr const char *malformed_name  = ": it is not a well-formed qualified name";

std::string dropped(const std::string &what, bool xacro, bool unbound, bool malformed)
{
    if(unbound || malformed)
        return "dropping " + what + (unbound ? unbound_reason : malformed_name);
    return (xacro ? "dropping unexpanded xacro " : "dropping unrecognized ") + what;
}

diagnostic_code attribute_code(sdf_attribute_class kind)
{
    if(kind == sdf_attribute_class::unread)
        return diagnostic_code::unsupported_element;
    const bool unnamed = kind == sdf_attribute_class::unbound || kind == sdf_attribute_class::malformed;
    return unnamed ? diagnostic_code::unbound_prefix : diagnostic_code::unknown_attribute;
}

std::string sdf_attribute_named(pugi::xml_node element, const sdf_noted &one)
{
    return "attribute '" + std::string(one.attribute.name()) + "' on " + sdf_named(element);
}

std::string attribute_message(pugi::xml_node element, const sdf_noted &one)
{
    const std::string what = sdf_attribute_named(element, one);
    if(one.kind == sdf_attribute_class::unread)
        return what + not_modeled + as_extension;
    return dropped(what, one.kind == sdf_attribute_class::xacro, one.kind == sdf_attribute_class::unbound, one.kind == sdf_attribute_class::malformed);
}

}

std::string sdf_named(pugi::xml_node element)
{
    const pugi::xml_attribute name = element.attribute("name");
    return '<' + std::string(element.name()) + (name ? " name='" + std::string(name.value()) + '\'' : std::string()) + '>';
}

std::string sdf_placed(pugi::xml_node element)
{
    return sdf_named(element) + " under <" + element.parent().name() + '>';
}

void warn_sdf_dropped(pugi::xml_node element, sdf_class kind, const sdf_input &in)
{
    const bool unbound   = kind == sdf_class::unbound;
    const bool malformed = kind == sdf_class::malformed;
    in.ctx.log.log(level::warn, unbound || malformed ? diagnostic_code::unbound_prefix : diagnostic_code::unknown_element, in.at(element),
                   dropped("element " + sdf_placed(element), kind == sdf_class::xacro, unbound, malformed));
}

void warn_sdf_kept(pugi::xml_node element, bool arrives, const sdf_input &in)
{
    in.ctx.log.log(level::warn, diagnostic_code::unknown_element, in.at(element), "unrecognized element " + sdf_placed(element) + (arrives ? kept_as_written : ""));
}

void warn_sdf_unread(pugi::xml_node element, bool arrives, const sdf_input &in)
{
    in.ctx.log.log(level::warn, diagnostic_code::unsupported_element, in.at(element),
                   sdf_named(element) + " in " + sdf_named(element.parent()) + not_modeled + (arrives ? as_extension : ""));
}

void warn_sdf_kept_attributes(pugi::xml_node element, const std::vector<sdf_noted> &noted, bool arrives, const sdf_input &in)
{
    if(noted.empty())
        return;
    const std::vector<source_location> places = attribute_locations({in.text, in.lines, in.ctx.document, in.ctx.log}, element);
    for(const sdf_noted &one : noted)
        in.ctx.log.log(level::warn, attribute_code(one.kind), places[one.position], "unrecognized " + sdf_attribute_named(element, one) + (arrives ? kept_as_written : ""));
}

void warn_sdf_attributes(pugi::xml_node element, const std::vector<sdf_noted> &noted, const sdf_input &in)
{
    if(noted.empty())
        return;
    const std::vector<source_location> places = attribute_locations({in.text, in.lines, in.ctx.document, in.ctx.log}, element);
    for(const sdf_noted &one : noted)
        in.ctx.log.log(level::warn, attribute_code(one.kind), places[one.position], attribute_message(element, one));
}

}
