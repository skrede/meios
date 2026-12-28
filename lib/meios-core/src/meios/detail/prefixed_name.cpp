#include "xacro_names.h"
#include "prefixed_name.h"

#include <pugixml.hpp>

#include <vector>
#include <cstddef>
#include <string_view>

namespace meios::detail
{

namespace
{

prefixed_kind judged(name_fault fault, const expanded_name &name)
{
    if(fault != name_fault::none)
        return fault == name_fault::unbound ? prefixed_kind::unbound : prefixed_kind::malformed;
    return xacro_namespace_uri(name.ns) ? prefixed_kind::xacro : prefixed_kind::foreign;
}

}

prefixed_kind classify_prefixed_element(pugi::xml_node element, namespace_scope &above)
{
    if(xacro_qualified(element.name()))
        return prefixed_kind::xacro;
    std::vector<declaration_report> faults;
    expanded_name name;
    const std::size_t mark = above.enter(element, true, faults);
    const name_fault fault = above.element_name(element.name(), name);
    above.leave(mark);
    return judged(fault, name);
}

prefixed_kind classify_prefixed_attribute(std::string_view qname, const namespace_scope &scope)
{
    if(xacro_qualified(qname))
        return prefixed_kind::xacro;
    expanded_name name;
    const name_fault fault = scope.attribute_name(qname, name);
    return judged(fault, name);
}

}
