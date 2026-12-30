#ifndef HPP_GUARD_MEIOS_BUNDLE_REPLAY_H
#define HPP_GUARD_MEIOS_BUNDLE_REPLAY_H

#include "meios/model/tree.h"
#include "meios/model/model.h"

#include "meios/records/robot_info.h"

#include "meios/sink/replay_model.h"

#include "meios/diagnostic/log_sink.h"

namespace meios
{

// Each form returns false, and has not called the sink, where the robot has a loop and the sink no on_loop. A tree holds no
// constraints, but a joint of it may close a loop, as in the base of a closed chain; it comes after the others.
template <typename Sink>
bool replay(const tree<double> &robot, Sink &sink, log_sink &log)
{
    if(!detail::ready_for_loops(sink) && detail::refuse_loops(log, robot.joints, {}))
        return false;
    detail::replay_structure(robot_info{ .name = robot.name, .version = {} }, robot, sink);
    sink.finish();
    return true;
}

template <typename Sink>
bool replay(const model<double> &robot, Sink &sink, log_sink &log)
{
    return replay_model(robot, sink, log);
}

// The forms without a log report nowhere what the sink cannot take; pass a log to be told.
template <typename Sink>
bool replay(const tree<double> &robot, Sink &sink)
{
    log_sink silent;
    return replay(robot, sink, silent);
}

template <typename Sink>
bool replay(const model<double> &robot, Sink &sink)
{
    log_sink silent;
    return replay_model(robot, sink, silent);
}

}

#endif
