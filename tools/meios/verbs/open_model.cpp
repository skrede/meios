#include "open_model.h"
#include "deferred_error_sink.h"

#include "meios/sdf/load.h"

#include "meios/urdf/load.h"

#include "meios/load/load_result.h"
#include "meios/load/common_load_options.h"

#include "meios/io/source_stack.h"

#include "meios/diagnostic/level.h"
#include "meios/diagnostic/load_error.h"
#include "meios/diagnostic/missing_asset.h"
#include "meios/diagnostic/capturing_log_sink.h"

#include "meios/expected.h"

#include <utility>
#include <optional>
#include <filesystem>

namespace meios::cli
{

namespace
{

expected<load_result, load_error> loaded_as_urdf(const std::filesystem::path &path, const common_load_options &shared, topology_policy topology, source_stack &sources,
                                                 capturing_log_sink &log)
{
    urdf_load_options opts;
    static_cast<common_load_options &>(opts) = shared;
    opts.topology                            = topology;
    return load_urdf(path, opts, sources, log);
}

expected<load_result, load_error> loaded_as_sdf(const std::filesystem::path &path, const common_load_options &shared, source_stack &sources, capturing_log_sink &log)
{
    sdf_load_options opts;
    static_cast<common_load_options &>(opts) = shared;
    return load_sdf(path, opts, sources, log);
}

// These verbs describe a robot, and which mesh was not found is part of that.
common_load_options describing_options(const verb_context &ctx)
{
    common_load_options opts;
    opts.on_missing    = missing_asset::warn;
    opts.package_roots = to_paths(ctx.package_paths);
    return opts;
}

}

std::optional<opened_model> open_model(const verb_context &ctx, topology_policy topology, verb_io &io)
{
    deferred_error_sink sink(io.log);
    counting_sink arriving(sink, io.errors);
    capturing_log_sink capture(arriving);
    const std::filesystem::path path = positional(ctx, 0);
    const document_format format     = format_of(path);
    const common_load_options shared = describing_options(ctx);
    source_stack sources             = build_sources(shared.package_roots, capture);

    expected<load_result, load_error> loaded = format == document_format::sdf ? loaded_as_sdf(path, shared, sources, capture) : loaded_as_urdf(path, shared, topology, sources, capture);
    if(!loaded)
    {
        io.log.log(level::error, loaded.error().code, loaded.error().loc, loaded.error().message);
        return std::nullopt;
    }
    if(sink.errors() != 0)
    {
        sink.replay_first(io.log);
        return std::nullopt;
    }
    return opened_model{std::move(loaded->robot), format};
}

}
