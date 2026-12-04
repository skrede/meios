#ifndef HPP_GUARD_MEIOS_SCAN_COLLADA_SCANNER_H
#define HPP_GUARD_MEIOS_SCAN_COLLADA_SCANNER_H

#include "meios/io/resolved_asset.h"

#include "meios/diagnostic/log_sink.h"

#include <string>
#include <vector>

namespace meios
{

class scanner_registry;

// COLLADA 1.4 holds the path in <init_from> text and 1.5 in a <ref> child; a leading file:// is stripped and
// percent-escapes decoded.
class collada_scanner
{
public:
    std::vector<std::string> scan(const resolved_asset &asset, log_sink &log);
};

void register_collada_scanner(scanner_registry &registry);

}

#endif
