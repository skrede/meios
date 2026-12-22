#ifndef HPP_GUARD_MEIOS_MODEL_SINK_WORLD_RECORDER_H
#define HPP_GUARD_MEIOS_MODEL_SINK_WORLD_RECORDER_H

#include "meios/sink/detail/first_error_capture.h"

#include "meios/records/link.h"
#include "meios/records/frame.h"
#include "meios/records/joint.h"
#include "meios/records/material.h"
#include "meios/records/extension.h"
#include "meios/records/robot_info.h"
#include "meios/records/floating_root.h"
#include "meios/records/loop_constraint.h"

#include "meios/model/model.h"
#include "meios/model/topology.h"
#include "meios/model/structure.h"

#include "meios/diagnostic/level.h"
#include "meios/diagnostic/log_sink.h"
#include "meios/diagnostic/diagnostic_code.h"
#include "meios/diagnostic/source_location.h"
#include "meios/diagnostic/topology_policy.h"

#include <utility>
#include <optional>

namespace meios
{

class world_recorder
{
public:
    world_recorder(log_sink &log, topology_policy policy)
            : m_log(log)
            , m_policy(policy)
            , m_model()
            , m_ok(true)
            , m_first_failure()
    {
    }

    void on_robot(const robot_info &robot)
    {
        m_model.name = robot.name;
        m_model.version = robot.version;
    }

    void on_material(const material<double> &mat)
    {
        m_model.materials.push_back(mat);
    }

    // emplace keeps the first insert, the index the model's linear scan finds, so both lookups agree on a duplicate.
    void on_link(const link<double> &node)
    {
        m_model.link_index.emplace(node.name, static_cast<int>(m_model.links.size()));
        m_model.links.push_back(node);
    }

    void on_joint(const joint<double> &edge)
    {
        m_model.joint_index.emplace(edge.name, static_cast<int>(m_model.joints.size()));
        m_model.joints.push_back(edge);
    }

    void on_frame(const frame<double> &item)
    {
        m_model.frames.push_back(item);
    }

    void on_extension(const extension &item)
    {
        m_model.extensions.push_back(item);
    }

    void on_floating_root(const floating_root<double> &item)
    {
        m_model.floating_roots.push_back(item);
    }

    void on_loop(const loop_constraint<double> &item)
    {
        m_model.loops.push_back(item);
    }

    void finish()
    {
        detail::first_error_capture capture(m_log, m_first_failure);
        const topology_result topo = reconstruct_topology(m_model.links, m_model.joints, capture, m_policy);
        const bool indexed         = indexes_agree(capture);
        m_model.topo               = topo.topo;
        m_ok                       = topo.ok && indexed;
        m_model.kind               = m_model.loops.empty() ? structure::tree : structure::closed_chain;
    }

    bool ok() const
    {
        return m_ok;
    }

    const std::optional<source_location> &first_failure() const
    {
        return m_first_failure;
    }

    const model<double> &result() const
    {
        return m_model;
    }

    model<double> take_model()
    {
        return std::move(m_model);
    }

private:
    log_sink &m_log;
    topology_policy m_policy;
    model<double> m_model;
    bool m_ok;
    std::optional<source_location> m_first_failure;

    // Defense in depth for a model assembled without the load rules, which refuse a shared name earlier; reported
    // rather than asserted so a release build says so too, and no policy grades it.
    bool indexes_agree(log_sink &log)
    {
        if(m_model.link_index.size() == m_model.links.size() && m_model.joint_index.size() == m_model.joints.size())
            return true;
        log.log(level::error, diagnostic_code::duplicate_name, source_location{}, "the model's name index and its records disagree on size");
        return false;
    }
};

}

#endif
