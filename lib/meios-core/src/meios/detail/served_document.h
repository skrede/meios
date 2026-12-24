#ifndef HPP_GUARD_MEIOS_DETAIL_SERVED_DOCUMENT_H
#define HPP_GUARD_MEIOS_DETAIL_SERVED_DOCUMENT_H

#include <string>
#include <cstddef>

namespace meios::detail
{

// The layer is a rank in the expansion's source stack, which no step of the expansion reorders.
struct served_document
{
    std::size_t layer;
    std::string package;
    std::string relative;
};

}

#endif
