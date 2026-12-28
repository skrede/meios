#include "walk.h"

#include "meios/detail/xml_namespace.h"

#include "meios/diagnostic/level.h"
#include "meios/diagnostic/log_sink.h"
#include "meios/diagnostic/diagnostic_code.h"

#include <pugixml.hpp>

#include <string>
#include <string_view>

namespace meios::detail
{

void ignore_sdf_declarations(pugi::xml_node element, bool delivered, const sdf_input &in)
{
    const auto warn = [&](diagnostic_code code, const std::string &what, std::string_view rule)
    { in.ctx.log.log(level::warn, code, in.at(element), "ignoring " + what + " on " + sdf_named(element) + ": " + std::string(rule)); };
    for(pugi::xml_attribute attr : element.attributes())
    {
        const std::string name = attr.name();
        if(!is_declaration(name))
            continue;
        const bool is_default         = name == "xmlns";
        const std::string uri         = attr.value();
        const declaration_fault fault = classify_declaration(name, uri);
        if(is_default && !uri.empty())
        {
            warn(diagnostic_code::extension_ignored, "default namespace \"" + uri + '"', "SDF elements are in no namespace");
            // Emptied, not removed: the place of an attribute is found by its position in the tag.
            attr.set_value("");
        }
        if(fault != declaration_fault::none && (is_default || !delivered))
            warn(diagnostic_code::unbound_prefix, "declaration '" + name + '\'', declaration_rule(fault));
    }
}

}
