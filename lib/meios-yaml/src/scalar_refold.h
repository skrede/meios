#ifndef HPP_GUARD_MEIOS_YAML_SCALAR_REFOLD_H
#define HPP_GUARD_MEIOS_YAML_SCALAR_REFOLD_H

#include "document_breaks.h"

#include <span>
#include <string>
#include <cstddef>
#include <string_view>

namespace meios::detail
{

std::string refolded(std::string value, std::string_view source, std::span<const separator> separators, std::size_t from);

}

#endif
