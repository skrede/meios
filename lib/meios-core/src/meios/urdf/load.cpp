#include "load_stage.h"
#include "load_display.h"

#include "meios/urdf/load.h"

#include "meios/io/source_stack.h"
#include "meios/io/source_handle.h"
#include "meios/io/directory_source.h"
#include "meios/io/unpacked_display.h"

#include "meios/diagnostic/log_sink.h"
#include "meios/diagnostic/capturing_log_sink.h"

#include <vector>
#include <filesystem>

namespace meios
{

namespace
{

source_stack build_sources(const std::vector<std::filesystem::path> &roots, log_sink &log)
{
    source_stack sources;
    for(const std::filesystem::path &root : roots)
        sources.push_back(source_handle(directory_source(root, log)));
    return sources;
}

}

expected<load_result, load_error> load_urdf(const std::filesystem::path &path,
                                            const urdf_load_options &opts, log_sink &log)
{
    capturing_log_sink capture(log);
    source_stack sources = build_sources(opts.package_roots, capture);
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

expected<load_result, load_error> load_urdf(const std::filesystem::path &path, const urdf_load_options &opts)
{
    log_sink silent;
    return load_urdf(path, opts, silent);
}

}
