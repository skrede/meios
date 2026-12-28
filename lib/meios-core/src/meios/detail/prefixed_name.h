#ifndef HPP_GUARD_MEIOS_DETAIL_PREFIXED_NAME_H
#define HPP_GUARD_MEIOS_DETAIL_PREFIXED_NAME_H

#include "xml_namespace.h"

#include <pugixml.hpp>

#include <string_view>

namespace meios::detail
{

enum class prefixed_kind
{
    foreign,
    xacro,
    unbound,
    malformed
};

// The scope holds the declarations above the element, and is left as it was found. A name without a prefix is judged by
// the default namespace the element declares itself, and is foreign where nothing is wrong with it.
prefixed_kind classify_prefixed_element(pugi::xml_node element, namespace_scope &above);

// Takes a name that holds a colon. Here the scope holds the declarations of the element that carries the attribute as well.
prefixed_kind classify_prefixed_attribute(std::string_view qname, const namespace_scope &scope);

}

#endif
