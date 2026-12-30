#ifndef HPP_GUARD_MEIOS_URDF_LOAD_INTO_H
#define HPP_GUARD_MEIOS_URDF_LOAD_INTO_H

#include "meios/urdf/load.h"
#include "meios/urdf/load_result.h"

#include "meios/sink/model_sink.h"
#include "meios/sink/replay_model.h"

#include "meios/diagnostic/log_sink.h"
#include "meios/diagnostic/load_error.h"
#include "meios/diagnostic/completeness.h"
#include "meios/diagnostic/capturing_log_sink.h"
#include "meios/diagnostic/captured_diagnostic.h"

#include "meios/expected.h"

#include <vector>
#include <utility>
#include <iterator>
#include <filesystem>

namespace meios::detail
{

// The sink is reached only on the success arm, the whole atomicity guarantee: a consumer needs no rollback.
template <typename Sink>
    requires model_sink<Sink>
load_summary emit_on_success(expected<load_result, load_error> loaded, Sink &sink, log_sink &log)
{
    if(!loaded)
        return load_summary{ std::move(loaded.error().diagnostics), completeness::none };
    capturing_log_sink capture{ log };
    replay_model(loaded->robot, sink, capture);
    std::vector<captured_diagnostic> undelivered = capture.records();
    loaded->diagnostics.insert(loaded->diagnostics.end(), std::make_move_iterator(undelivered.begin()),
                               std::make_move_iterator(undelivered.end()));
    return load_summary{ std::move(loaded->diagnostics), loaded->claims };
}

}

namespace meios
{

template <typename Sink>
    requires model_sink<Sink>
load_summary load_urdf_into(const std::filesystem::path &path, const urdf_load_options &opts, Sink &sink,
                            log_sink &log)
{
    return detail::emit_on_success(load_urdf(path, opts, log), sink, log);
}

// The stack is the caller's, built against this same capture and kept past the call, as load_urdf() takes it; the deleted
// twin names that intent and keeps refusing a temporary should the parameter ever be relaxed to const.
template <typename Sink>
    requires model_sink<Sink>
load_summary load_urdf_into(const std::filesystem::path &path, const urdf_load_options &opts, source_stack &sources, Sink &sink,
                            capturing_log_sink &log)
{
    return detail::emit_on_success(load_urdf(path, opts, sources, log), sink, log);
}

template <typename Sink>
    requires model_sink<Sink>
load_summary load_urdf_into(const std::filesystem::path &path, const urdf_load_options &opts, source_stack &&sources, Sink &sink,
                            capturing_log_sink &log) = delete;

template <typename Sink>
    requires model_sink<Sink>
load_summary load_urdf_into(const served_reference &document, const urdf_load_options &opts, source_stack &sources, Sink &sink,
                            capturing_log_sink &log)
{
    return detail::emit_on_success(load_urdf(document, opts, sources, log), sink, log);
}

template <typename Sink>
    requires model_sink<Sink>
load_summary load_urdf_into(const served_reference &document, const urdf_load_options &opts, source_stack &&sources, Sink &sink,
                            capturing_log_sink &log) = delete;

template <typename Sink>
    requires model_sink<Sink>
load_summary load_urdf_into(const std::filesystem::path &path, const urdf_load_options &opts, Sink &sink)
{
    log_sink silent;
    return detail::emit_on_success(load_urdf(path, opts), sink, silent);
}

template <typename Sink>
    requires model_sink<Sink>
load_summary load_into(const std::filesystem::path &path, const load_options &opts, Sink &sink, log_sink &log)
{
    return load_urdf_into(path, opts, sink, log);
}

template <typename Sink>
    requires model_sink<Sink>
load_summary load_into(const std::filesystem::path &path, const load_options &opts, source_stack &sources, Sink &sink,
                       capturing_log_sink &log)
{
    return load_urdf_into(path, opts, sources, sink, log);
}

template <typename Sink>
    requires model_sink<Sink>
load_summary load_into(const std::filesystem::path &path, const load_options &opts, source_stack &&sources, Sink &sink,
                       capturing_log_sink &log) = delete;

template <typename Sink>
    requires model_sink<Sink>
load_summary load_into(const served_reference &document, const load_options &opts, source_stack &sources, Sink &sink,
                       capturing_log_sink &log)
{
    return load_urdf_into(document, opts, sources, sink, log);
}

template <typename Sink>
    requires model_sink<Sink>
load_summary load_into(const served_reference &document, const load_options &opts, source_stack &&sources, Sink &sink,
                       capturing_log_sink &log) = delete;

template <typename Sink>
    requires model_sink<Sink>
load_summary load_into(const std::filesystem::path &path, const load_options &opts, Sink &sink)
{
    return load_urdf_into(path, opts, sink);
}

}

#endif
