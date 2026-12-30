#include "load_stage.h"
#include "load_display.h"

#include "meios/urdf/load.h"

#include "meios/load/load_outcome.h"
#include "meios/load/acquire_served.h"

#include "meios/io/source_stack.h"
#include "meios/io/served_reference.h"
#include "meios/io/unpacked_display.h"

#include "meios/diagnostic/log_sink.h"
#include "meios/diagnostic/capturing_log_sink.h"

#include <utility>
#include <filesystem>

namespace meios
{

expected<load_result, load_error> load_urdf(const std::filesystem::path &path,
                                            const urdf_load_options &opts, log_sink &log)
{
    capturing_log_sink capture(log);
    source_stack sources = detail::sources_of(opts.package_roots, capture);
    return load_urdf(path, opts, sources, capture);
}

expected<load_result, load_error> load_urdf(const std::filesystem::path &path,
                                            const urdf_load_options &opts, source_stack &sources,
                                            capturing_log_sink &log)
{
    capture_window window(log);
    detail::showing_log_sink showing(sources, window.log());
    return detail::shown_outcome(detail::drive_load(path, opts, sources, window, showing), sources);
}

expected<load_result, load_error> load_urdf(const served_reference &document,
                                            const urdf_load_options &opts, source_stack &sources,
                                            capturing_log_sink &log)
{
    capture_window window(log);
    detail::showing_log_sink showing(sources, window.log());
    expected<detail::served_text, load_error> acquired = detail::acquire_served(document, sources, window, showing);
    if(!acquired)
        return detail::shown_outcome(unexpected<load_error>(std::move(acquired.error())), sources);
    return detail::shown_outcome(detail::drive_text(acquired->text, acquired->document, opts, sources, window, showing), sources);
}

expected<load_result, load_error> load_urdf(const std::filesystem::path &path, const urdf_load_options &opts)
{
    log_sink silent;
    return load_urdf(path, opts, silent);
}

}
