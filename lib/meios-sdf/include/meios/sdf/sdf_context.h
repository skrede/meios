#ifndef HPP_GUARD_MEIOS_SDF_SDF_CONTEXT_H
#define HPP_GUARD_MEIOS_SDF_SDF_CONTEXT_H

#include "meios/sdf/plugin_policy.h"

#include "meios/diagnostic/log_sink.h"
#include "meios/diagnostic/strictness.h"
#include "meios/diagnostic/completeness.h"
#include "meios/diagnostic/missing_asset.h"

#include <vector>
#include <filesystem>

namespace meios
{

class source_stack;

struct sdf_context
{
    source_stack &sources;
    log_sink &log;
    missing_asset on_missing;
    plugin_policy plugins;
    strictness strict;
    std::filesystem::path document;
    // A skip policy suppresses the diagnostic, never the drop it reports; a suppressed one records its claims here.
    completeness withheld;
    // An asset path may also reach the directories of the input, of the file it is written in and of the source layers.
    std::vector<std::filesystem::path> package_roots;
};

}

#endif
