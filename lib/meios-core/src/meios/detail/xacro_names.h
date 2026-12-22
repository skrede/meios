#ifndef HPP_GUARD_MEIOS_DETAIL_XACRO_NAMES_H
#define HPP_GUARD_MEIOS_DETAIL_XACRO_NAMES_H

#include <string_view>

namespace meios::detail
{

// xacro 2.1.1 recognizes its constructs by this literal prefix, whatever URI the prefix is bound to.
inline bool xacro_qualified(std::string_view qname)
{
    return qname.starts_with("xacro:");
}

// The expander evaluates it like any attribute of its element, so a failing one refuses, but never writes nor lifts it.
inline bool xacro_declaration(std::string_view name)
{
    return name == "xmlns:xacro";
}

inline bool xacro_namespace_uri(std::string_view uri)
{
    return uri == "http://www.ros.org/wiki/xacro" || uri == "http://ros.org/wiki/xacro" || uri == "http://wiki.ros.org/xacro";
}

}

#endif
