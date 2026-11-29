#ifndef HPP_GUARD_MEIOS_CORE_IO_LAYER_PACKAGE_H
#define HPP_GUARD_MEIOS_CORE_IO_LAYER_PACKAGE_H

#include "beside_containment.h"

#include <filesystem>

namespace meios
{
class source_stack;
}

namespace meios::detail
{

// A landing is admitted where its canonical target lies in a directory a layer that names paths holds
// as a package's; a landing spelled inside such a directory whose target escapes it is admitted only
// into the sources of the package the layer holds it as. Every layer is asked quietly.
contained_read_result admit_layer_package(source_stack &sources, const std::filesystem::path &landing);

}

#endif
