#ifndef HPP_GUARD_MEIOS_URDF_LOAD_H
#define HPP_GUARD_MEIOS_URDF_LOAD_H

#include "meios/urdf/policy.h"
#include "meios/urdf/load_result.h"

#include "meios/diagnostic/load_error.h"
#include "meios/diagnostic/missing_asset.h"
#include "meios/diagnostic/topology_policy.h"

#include "meios/model/model.h"

#include "meios/config.h"
#include "meios/expected.h"

#include "meios/io/served_reference.h"

#include "meios/xacro/eval_policy.h"
#include "meios/xacro/include_options.h"

#ifdef MEIOS_HAS_YAML
    #include "meios/yaml/parser.h"
#endif

#include "meios/diagnostic/log_sink.h"
#include "meios/diagnostic/capturing_log_sink.h"

#include <map>
#include <memory>
#include <string>
#include <vector>
#include <filesystem>

namespace meios
{

class source_stack;
class evaluator_handle;
class yaml_parser_handle;

struct urdf_load_options
{
    // The body names the module's factory, so linking a caller pulls the archive member in without a static registrar.
    // The gate is a generated installed header: a target's compile definition never reaches an installed consumer.
    urdf_load_options()
        : on_missing(missing_asset::fail),
          topology(topology_policy::fail),
          materials(material_policy::warn),
          strict(strictness::fail),
          eval(eval_policy::fail),
          includes(),
          backend(),
          yaml(),
          package_roots(),
          args()
    {
#ifdef MEIOS_HAS_YAML
        yaml = make_yaml_parser();
#endif
    }

    missing_asset   on_missing;
    topology_policy topology;
    material_policy materials;
    strictness      strict;
    eval_policy     eval;
    include_options includes;

    std::shared_ptr<evaluator_handle> backend;

    std::shared_ptr<const yaml_parser_handle> yaml;

    std::vector<std::filesystem::path> package_roots;

    // The declared default is seeded only if absent, so a name set here wins over the document's <xacro:arg> default.
    std::map<std::string, std::string> args;
};

expected<load_result, load_error> load_urdf(const std::filesystem::path &path,
                                            const urdf_load_options &opts, log_sink &log);

// Build the caller's sources against this same capture: a source reports through the sink it was constructed with, so
// otherwise the load can neither see nor refuse on its errors.
expected<load_result, load_error> load_urdf(const std::filesystem::path &path,
                                            const urdf_load_options &opts, source_stack &sources,
                                            capturing_log_sink &log);

// The layer that answers the document is the one its relative paths are asked of. A layer serving bytes owns the files
// the model then names, so keep the stack as long as the model.
expected<load_result, load_error> load_urdf(const served_reference &document,
                                            const urdf_load_options &opts, source_stack &sources,
                                            capturing_log_sink &log);

expected<load_result, load_error> load_urdf(const std::filesystem::path &path,
                                            const urdf_load_options &opts = {});

// The names from before each format had its own functions. They keep existing callers compiling and go before a stable release.
using load_options = urdf_load_options;

inline expected<load_result, load_error> load(const std::filesystem::path &path, const load_options &opts, log_sink &log)
{
    return load_urdf(path, opts, log);
}

inline expected<load_result, load_error> load(const std::filesystem::path &path, const load_options &opts, source_stack &sources,
                                              capturing_log_sink &log)
{
    return load_urdf(path, opts, sources, log);
}

inline expected<load_result, load_error> load(const served_reference &document, const load_options &opts, source_stack &sources,
                                              capturing_log_sink &log)
{
    return load_urdf(document, opts, sources, log);
}

inline expected<load_result, load_error> load(const std::filesystem::path &path, const load_options &opts = {})
{
    return load_urdf(path, opts);
}

}

#endif
