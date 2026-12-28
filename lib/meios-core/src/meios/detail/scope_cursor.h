#ifndef HPP_GUARD_MEIOS_DETAIL_SCOPE_CURSOR_H
#define HPP_GUARD_MEIOS_DETAIL_SCOPE_CURSOR_H

#include "xml_namespace.h"

#include <pugixml.hpp>

#include <vector>
#include <cstddef>

namespace meios::detail
{

// Holds the declarations in scope at one element and moves by entering and leaving only the levels that differ, so a
// document of many siblings does not enter their shared ancestors once for each.
class scope_cursor
{
    struct level
    {
        pugi::xml_node element;
        std::size_t mark;
    };

public:
    // The declarations of host and its ancestors, without the default ones.
    namespace_scope &at(pugi::xml_node host);

private:
    std::vector<level> m_open;
    namespace_scope m_scope;
};

}

#endif
