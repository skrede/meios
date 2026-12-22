#ifndef HPP_GUARD_MEIOS_BUNDLE_REPLAY_H
#define HPP_GUARD_MEIOS_BUNDLE_REPLAY_H

#include "meios/model/tree.h"
#include "meios/model/model.h"

#include "meios/records/link.h"
#include "meios/records/joint.h"
#include "meios/records/material.h"
#include "meios/records/robot_info.h"

#include "meios/sink/replay_model.h"

#include "meios/diagnostic/log_sink.h"

namespace meios
{

template <typename Sink>
void replay(const tree<double> &robot, Sink &sink)
{
    robot_info info{};
    info.name = robot.name;
    sink.on_robot(info);
    for(const material<double> &mat : robot.materials)
        sink.on_material(mat);
    for(const link<double> &node : robot.links)
        sink.on_link(node);
    for(const joint<double> &edge : robot.joints)
        sink.on_joint(edge);
    sink.finish();
}

// A tree carries none of the optional streams, so there is nothing to report undelivered.
template <typename Sink>
void replay(const tree<double> &robot, Sink &sink, log_sink &)
{
    replay(robot, sink);
}

template <typename Sink>
void replay(const model<double> &robot, Sink &sink, log_sink &log)
{
    replay_model(robot, sink, log);
}

// This form reports what the sink cannot take nowhere; pass a log to be told.
template <typename Sink>
void replay(const model<double> &robot, Sink &sink)
{
    log_sink silent;
    replay_model(robot, sink, silent);
}

}

#endif
