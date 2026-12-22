#ifndef HPP_GUARD_MEIOS_MODEL_SINK_DETAIL_UNDELIVERED_H
#define HPP_GUARD_MEIOS_MODEL_SINK_DETAIL_UNDELIVERED_H

#include "meios/diagnostic/level.h"
#include "meios/diagnostic/log_sink.h"
#include "meios/diagnostic/diagnostic_code.h"
#include "meios/diagnostic/source_location.h"

#include <string>
#include <cstddef>
#include <string_view>

namespace meios::detail
{

struct undelivered_count
{
    std::size_t frames;
    std::size_t extensions;
    std::size_t floating_roots;
    std::size_t loops;
};

inline void report_undelivered_stream(log_sink &log, std::size_t count, std::string_view singular, std::string_view plural, std::string_view callback)
{
    if(count == 0)
        return;
    std::string message = std::to_string(count) + ' ';
    message.append(count == 1 ? singular : plural);
    message.append(" not delivered: the sink has no ");
    message.append(callback);
    log.log(level::info, diagnostic_code::undelivered_data, source_location{}, message);
}

inline void report_undelivered(log_sink &log, const undelivered_count &count)
{
    report_undelivered_stream(log, count.frames, "frame", "frames", "on_frame");
    report_undelivered_stream(log, count.extensions, "extension", "extensions", "on_extension");
    report_undelivered_stream(log, count.floating_roots, "floating root", "floating roots", "on_floating_root");
    report_undelivered_stream(log, count.loops, "loop constraint", "loop constraints", "on_loop");
}

}

#endif
