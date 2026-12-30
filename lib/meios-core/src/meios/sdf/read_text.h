#ifndef HPP_GUARD_MEIOS_SDF_READ_TEXT_H
#define HPP_GUARD_MEIOS_SDF_READ_TEXT_H

#include "meios/detail/asset_origins.h"

#include <optional>
#include <functional>
#include <string_view>

namespace meios
{

struct erased_sink;
struct sdf_context;

namespace detail
{

// The origins carry what sdf_context has no member for: the source layer that served the document, which its relative
// references are asked of.
void read_sdf_text(std::string_view source, sdf_context &context, std::optional<std::reference_wrapper<asset_origins>> origins, erased_sink &sink);

}

}

#endif
