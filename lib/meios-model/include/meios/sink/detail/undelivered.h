#ifndef HPP_GUARD_MEIOS_MODEL_SINK_DETAIL_UNDELIVERED_H
#define HPP_GUARD_MEIOS_MODEL_SINK_DETAIL_UNDELIVERED_H

#include "meios/sink/sink_capabilities.h"

#include "meios/records/joint.h"
#include "meios/records/floating_root.h"
#include "meios/records/loop_constraint.h"

#include "meios/math/vector3.h"
#include "meios/math/rotations.h"
#include "meios/math/transform.h"

#include "meios/diagnostic/level.h"
#include "meios/diagnostic/log_sink.h"
#include "meios/diagnostic/diagnostic_code.h"
#include "meios/diagnostic/source_location.h"

#include <string>
#include <vector>
#include <cstddef>
#include <concepts>
#include <algorithm>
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
    report_undelivered_stream(log, level::error, count.loops, "loop constraint", "loop constraints", "on_loop");
}

// A wrapper of another sink, such as sink_adapter, has on_loop whatever that other sink takes, and answers for it.
template <typename Sink>
bool ready_for_loops(const Sink &sink)
{
    if constexpr(requires(Sink &any) { any.accepts_loops(); })
    {
        static_assert(requires { { sink.accepts_loops() } -> std::convertible_to<bool>; }, "accepts_loops has to be const and return bool");
        return takes_loops<Sink> && sink.accepts_loops();
    }
    else
        return takes_loops<Sink>;
}

// A program can build a model with a closing joint and no constraint, or the other way round, and a sink that knows no
// loops loses something by either alone. Has to be asked before the first call to the sink.
inline bool refuse_loops(log_sink &log, const std::vector<joint<double>> &joints, const std::vector<loop_constraint<double>> &loops)
{
    const std::vector<joint<double>>::const_iterator first = std::ranges::find(joints, true, &joint<double>::closes_loop);
    if(loops.empty() && first == joints.end())
        return false;
    const std::size_t count  = loops.empty() ? static_cast<std::size_t>(std::ranges::count(joints, true, &joint<double>::closes_loop)) : loops.size();
    const source_location at = first == joints.end() ? source_location{} : first->origin_loc.value_or(source_location{});
    log.log(level::error, diagnostic_code::undelivered_data, at,
            "the model closes " + std::to_string(count) + (count == 1 ? " loop" : " loops") + ", and the sink has no on_loop, so nothing was delivered");
    return true;
}

}

#endif
