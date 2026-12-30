#ifndef HPP_GUARD_MEIOS_MODEL_SINK_DETAIL_UNDELIVERED_H
#define HPP_GUARD_MEIOS_MODEL_SINK_DETAIL_UNDELIVERED_H

#include "meios/records/floating_root.h"

#include "meios/math/vector3.h"
#include "meios/math/rotations.h"
#include "meios/math/transform.h"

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
    bool displaced_root;
};

inline bool is_displaced(const transform<double> &placed)
{
    const vector3<double> &moved = placed.translation;
    const rpy<double> &turned    = placed.rotation;
    return moved.x != 0.0 || moved.y != 0.0 || moved.z != 0.0 || turned.roll != 0.0 || turned.pitch != 0.0 || turned.yaw != 0.0;
}

inline void count_undelivered_root(undelivered_count &count, const floating_root<double> &item)
{
    ++count.floating_roots;
    count.displaced_root = count.displaced_root || is_displaced(item.initial);
}

inline void report_undelivered_stream(log_sink &log, level lvl, std::size_t count, std::string_view singular, std::string_view plural, std::string_view ending)
{
    if(count == 0)
        return;
    std::string message = std::to_string(count) + ' ';
    message.append(count == 1 ? singular : plural);
    message.append(" not delivered: the sink has no ");
    message.append(ending);
    log.log(lvl, diagnostic_code::undelivered_data, source_location{}, message);
}

// A sink that knows no floating roots leaves a lone one at the identity anyway, so there its place is not lost.
inline void report_undelivered_roots(log_sink &log, const undelivered_count &count)
{
    const bool several = count.floating_roots > 1;
    const bool lost    = several || count.displaced_root;

    std::string ending = "on_floating_root";
    if(lost)
        ending += several ? ", so their places in the world are lost" : ", so its place in the world is lost";
    report_undelivered_stream(log, lost ? level::warn : level::info, count.floating_roots, "floating root", "floating roots", ending);
}

inline void report_undelivered(log_sink &log, const undelivered_count &count)
{
    report_undelivered_stream(log, level::info, count.frames, "frame", "frames", "on_frame");
    report_undelivered_stream(log, level::info, count.extensions, "extension", "extensions", "on_extension");
    report_undelivered_roots(log, count);
    report_undelivered_stream(log, level::info, count.loops, "loop constraint", "loop constraints", "on_loop");
}

}

#endif
