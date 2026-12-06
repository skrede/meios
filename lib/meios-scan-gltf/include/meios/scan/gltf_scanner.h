#ifndef HPP_GUARD_MEIOS_SCAN_GLTF_SCANNER_H
#define HPP_GUARD_MEIOS_SCAN_GLTF_SCANNER_H

#include "meios/io/resolved_asset.h"

#include "meios/diagnostic/log_sink.h"

#include <string>
#include <vector>

namespace meios
{

class scanner_registry;

// Reports only external images[].uri and buffers[].uri: data: URIs and the embedded GLB BIN chunk are skipped, so a
// fully embedded .glb has no external assets.
class gltf_scanner
{
public:
    std::vector<std::string> scan(const resolved_asset &asset, log_sink &log);
};

void register_gltf_scanner(scanner_registry &registry);

}

#endif
