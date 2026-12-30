#ifndef HPP_GUARD_MEIOS_MODEL_SINK_REPLAY_MODEL_H
#define HPP_GUARD_MEIOS_MODEL_SINK_REPLAY_MODEL_H

#include "meios/sink/model_sink.h"
#include "meios/sink/sink_capabilities.h"

#include "meios/sink/detail/undelivered.h"

#include "meios/model/model.h"

#include "meios/records/link.h"
#include "meios/records/frame.h"
#include "meios/records/joint.h"
#include "meios/records/material.h"
#include "meios/records/extension.h"
#include "meios/records/robot_info.h"
#include "meios/records/floating_root.h"
#include "meios/records/loop_constraint.h"

#include "meios/diagnostic/log_sink.h"

#include <vector>

namespace meios::detail
{

template <typename Sink>
void replay_joints(const std::vector<joint<double>> &joints, bool closing, Sink &sink)
{
    for(const joint<double> &edge : joints)
        if(edge.closes_loop == closing)
            sink.on_joint(edge);
}

template <typename Sink>
void replay_structure(const model<double> &robot, Sink &sink)
{
    sink.on_robot(robot_info{ .name = robot.name, .version = robot.version });
    for(const material<double> &mat : robot.materials)
        sink.on_material(mat);
    for(const link<double> &node : robot.links)
        sink.on_link(node);
    replay_joints(robot.joints, false, sink);
    replay_joints(robot.joints, true, sink);
}

template <typename Sink>
void replay_frames(const model<double> &robot, Sink &sink, undelivered_count &count)
{
    if constexpr(takes_frames<Sink>)
    {
        for(const frame<double> &item : robot.frames)
            sink.on_frame(item);
    }
    else
        count.frames = robot.frames.size();
}

template <typename Sink>
void replay_extensions(const model<double> &robot, Sink &sink, undelivered_count &count)
{
    if constexpr(takes_extensions<Sink>)
    {
        for(const extension &item : robot.extensions)
            sink.on_extension(item);
    }
    else
        count.extensions = robot.extensions.size();
}

template <typename Sink>
void replay_floating_roots(const model<double> &robot, Sink &sink, undelivered_count &count)
{
    if constexpr(takes_floating_roots<Sink>)
    {
        for(const floating_root<double> &item : robot.floating_roots)
            sink.on_floating_root(item);
    }
    else
    {
        for(const floating_root<double> &item : robot.floating_roots)
            count_undelivered_root(count, item);
    }
}

template <typename Sink>
void replay_loops(const model<double> &robot, Sink &sink, undelivered_count &count)
{
    if constexpr(takes_loops<Sink>)
    {
        for(const loop_constraint<double> &item : robot.loops)
            sink.on_loop(item);
    }
    else
        count.loops = robot.loops.size();
}

}

namespace meios
{

// Robot, materials, links, joints, frames, extensions, floating roots, loops, the undelivered report, then finish.
// Every tree joint comes before any closing joint, so a sink building a tree has placed both links a closing joint joins.
template <typename Sink>
    requires model_sink<Sink>
void replay_model(const model<double> &robot, Sink &sink, log_sink &log)
{
    detail::replay_structure(robot, sink);
    detail::undelivered_count count{};
    detail::replay_frames(robot, sink, count);
    detail::replay_extensions(robot, sink, count);
    detail::replay_floating_roots(robot, sink, count);
    detail::replay_loops(robot, sink, count);
    detail::report_undelivered(log, count);
    sink.finish();
}

}

#endif
