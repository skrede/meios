#include "read_text.h"

#include "meios/sdf/load.h"
#include "meios/sdf/sdf_context.h"

#include "meios/urdf/load_display.h"

#include "meios/load/acquire_text.h"
#include "meios/load/load_outcome.h"
#include "meios/load/acquire_served.h"

#include "meios/io/source_stack.h"
#include "meios/io/served_reference.h"
#include "meios/io/unpacked_display.h"

#include "meios/sink/erased_sink.h"
#include "meios/sink/world_recorder.h"

#include "meios/detail/writing_file.h"
#include "meios/detail/asset_origins.h"

#include "meios/diagnostic/completeness.h"
#include "meios/diagnostic/topology_policy.h"
#include "meios/diagnostic/capturing_log_sink.h"

#include <string>
#include <utility>
#include <optional>
#include <functional>
#include <string_view>

namespace meios
{

namespace
{

expected<load_result, load_error> load_text(std::string_view text, const detail::writing_file &document, const sdf_load_options &opts, source_stack &sources, capture_window &window)
{
    // The reader has judged loops and parents, and each floating root is a root of its own: the recorder only fills the topology.
    world_recorder recorder(window.log(), topology_policy::skip);
    sink_adapter<world_recorder> sink(recorder, window.log());
    detail::asset_origins origins(document);
    sdf_context ctx{sources, window.log(), opts.on_missing, opts.plugins, opts.strict, document.named, completeness::none, opts.package_roots};
    detail::read_sdf_text(text, ctx, std::ref(origins), sink);
    return detail::assembled(recorder, window, document.named, ctx.withheld);
}

}

expected<load_result, load_error> load_sdf(const std::filesystem::path &path, const sdf_load_options &opts, log_sink &log)
{
    capturing_log_sink capture(log);
    source_stack sources = detail::sources_of(opts.package_roots, capture);
    return load_sdf(path, opts, sources, capture);
}

expected<load_result, load_error> load_sdf(const std::filesystem::path &path, const sdf_load_options &opts, source_stack &sources, capturing_log_sink &log)
{
    capture_window window(log);
    expected<std::string, load_error> text = detail::acquire_load_text(path, window);
    if(!text)
        return detail::shown_outcome(unexpected<load_error>(std::move(text.error())), sources);
    return detail::shown_outcome(load_text(*text, {path, std::nullopt}, opts, sources, window), sources);
}

expected<load_result, load_error> load_sdf(const served_reference &document, const sdf_load_options &opts, source_stack &sources, capturing_log_sink &log)
{
    capture_window window(log);
    detail::showing_log_sink showing(sources, window.log());
    expected<detail::served_text, load_error> acquired = detail::acquire_served(document, sources, window, showing);
    if(!acquired)
        return detail::shown_outcome(unexpected<load_error>(std::move(acquired.error())), sources);
    return detail::shown_outcome(load_text(acquired->text, acquired->document, opts, sources, window), sources);
}

expected<load_result, load_error> load_sdf(const std::filesystem::path &path, const sdf_load_options &opts)
{
    log_sink silent;
    return load_sdf(path, opts, silent);
}

}
