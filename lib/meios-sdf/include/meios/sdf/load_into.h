#ifndef HPP_GUARD_MEIOS_SDF_LOAD_INTO_H
#define HPP_GUARD_MEIOS_SDF_LOAD_INTO_H

#include "meios/sdf/load.h"
#include "meios/sdf/sdf_load_options.h"

#include "meios/load/load_result.h"

#include "meios/sink/model_sink.h"

#include "meios/sink/detail/emit_on_success.h"

#include "meios/diagnostic/log_sink.h"

#include <filesystem>

namespace meios
{

template<typename Sink>
    requires model_sink<Sink>
load_summary load_sdf_into(const std::filesystem::path &path, const sdf_load_options &opts, Sink &sink, log_sink &log)
{
    return detail::emit_on_success(load_sdf(path, opts, log), sink, log);
}

template<typename Sink>
    requires model_sink<Sink>
load_summary load_sdf_into(const std::filesystem::path &path, const sdf_load_options &opts, Sink &sink)
{
    log_sink silent;
    return detail::emit_on_success(load_sdf(path, opts), sink, silent);
}

}

#endif
