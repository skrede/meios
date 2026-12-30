#ifndef HPP_GUARD_MEIOS_URDF_PARSE_CONTEXT_H
#define HPP_GUARD_MEIOS_URDF_PARSE_CONTEXT_H

#include "meios/urdf/policy.h"

#include "meios/diagnostic/log_sink.h"
#include "meios/diagnostic/completeness.h"
#include "meios/diagnostic/missing_asset.h"
#include "meios/diagnostic/topology_policy.h"

#include "meios/xacro/include_options.h"

#include <vector>
#include <optional>
#include <filesystem>
#include <functional>

namespace meios
{

class source_stack;
class core_evaluator;

namespace detail
{
class asset_origins;
}

struct parse_context
{
    source_stack   &sources;
    core_evaluator &eval;
    log_sink        &log;
    missing_asset   on_missing;
    topology_policy topology;
    material_policy materials;
    strictness      strict;
    std::filesystem::path document;
    // A skip policy suppresses the diagnostic, never the drop it reports; a suppressed one records its claims here.
    completeness withheld;
    // An asset path may also reach the directories of the input, of the file it is written in and of the source layers.
    std::vector<std::filesystem::path> package_roots;
    include_options includes;
    // Filled in by `load_urdf`. Without it every relative asset path counts as written in `document`.
    std::optional<std::reference_wrapper<detail::asset_origins>> origins;
};

}

#endif
