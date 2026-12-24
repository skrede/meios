#ifndef HPP_GUARD_MEIOS_IO_SERVED_REFERENCE_H
#define HPP_GUARD_MEIOS_IO_SERVED_REFERENCE_H

#include <string>

namespace meios
{

// A document as a source stack knows it, by its package and its path in it, rather than by a path on disk.
struct served_reference
{
    std::string package;
    std::string relative;
};

}

#endif
