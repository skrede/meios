#ifndef HPP_GUARD_MEIOS_YAML_BLOCK_REFOLD_H
#define HPP_GUARD_MEIOS_YAML_BLOCK_REFOLD_H

#include "document_breaks.h"

#include <span>
#include <string>
#include <cstddef>
#include <optional>
#include <string_view>

namespace meios::detail
{

std::optional<std::string> block_refolded(std::string_view value, std::string_view source, std::span<const separator> separators, std::size_t at);

}

#endif
