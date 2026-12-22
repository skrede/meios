#ifndef HPP_GUARD_MEIOS_XACRO_BLOCK_ENTRIES_H
#define HPP_GUARD_MEIOS_XACRO_BLOCK_ENTRIES_H

#include "macro_tables.h"

#include <pugixml.hpp>

#include <cstddef>

namespace meios::detail
{

// The element a call's argument expanded to, in a document the expansion owns. Insertion walks it again, the element
// itself or only its children, as `*` and `**` select. `kept` counts the kept bindings its author wrote it under.
struct parked_block
{
    pugi::xml_node node;
    bool content_only;
    emit_origin origin;
    std::size_t kept;
};

}

#endif
