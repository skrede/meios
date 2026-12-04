#ifndef HPP_GUARD_MEIOS_SCAN_GLTF_GLB_H
#define HPP_GUARD_MEIOS_SCAN_GLTF_GLB_H

#include "meios/diagnostic/log_sink.h"

#include <string>
#include <optional>
#include <string_view>

namespace meios::detail
{

bool looks_like_glb(std::string_view bytes);

// Only the header and the JSON chunk are validated; the BIN chunk is never read.
std::optional<std::string> extract_glb_json(std::string_view bytes, log_sink &log);

}

#endif
