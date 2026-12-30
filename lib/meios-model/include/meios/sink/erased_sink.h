#ifndef HPP_GUARD_MEIOS_MODEL_SINK_ERASED_SINK_H
#define HPP_GUARD_MEIOS_MODEL_SINK_ERASED_SINK_H

#include "meios/sink/sink_capabilities.h"

#include "meios/sink/detail/undelivered.h"

#include "meios/records/link.h"
#include "meios/records/frame.h"
#include "meios/records/joint.h"
#include "meios/records/material.h"
#include "meios/records/extension.h"
#include "meios/records/robot_info.h"
#include "meios/records/floating_root.h"
#include "meios/records/loop_constraint.h"

#include "meios/diagnostic/log_sink.h"

namespace meios
{

struct erased_sink
{
    erased_sink() = default;
    erased_sink(const erased_sink &) = default;
    erased_sink &operator=(const erased_sink &) = default;
    erased_sink(erased_sink &&) = default;
    erased_sink &operator=(erased_sink &&) = default;
    virtual ~erased_sink() = default;

    // Asked before the first call: a model with loops is not handed to a sink that answers no.
    virtual bool accepts_loops() const = 0;

    virtual void on_robot(const robot_info &robot) = 0;
    virtual void on_material(const material<double> &mat) = 0;
    virtual void on_link(const link<double> &node) = 0;
    virtual void on_joint(const joint<double> &edge) = 0;
    virtual void on_frame(const frame<double> &item) = 0;
    virtual void on_extension(const extension &item) = 0;
    virtual void on_floating_root(const floating_root<double> &item) = 0;
    virtual void on_loop(const loop_constraint<double> &item) = 0;
    virtual void finish() = 0;
};

template <typename Sink>
class sink_adapter final : public erased_sink
{
public:
    sink_adapter(Sink &sink, log_sink &log)
            : m_sink(sink)
            , m_log(log)
            , m_undelivered()
    {
    }

    bool accepts_loops() const override { return detail::ready_for_loops(m_sink); }

    void on_robot(const robot_info &robot) override { m_sink.on_robot(robot); }
    void on_material(const material<double> &mat) override { m_sink.on_material(mat); }
    void on_link(const link<double> &node) override { m_sink.on_link(node); }
    void on_joint(const joint<double> &edge) override { m_sink.on_joint(edge); }

    void on_frame(const frame<double> &item) override
    {
        if constexpr(takes_frames<Sink>)
            m_sink.on_frame(item);
        else
            ++m_undelivered.frames;
    }

    void on_extension(const extension &item) override
    {
        if constexpr(takes_extensions<Sink>)
            m_sink.on_extension(item);
        else
            ++m_undelivered.extensions;
    }

    void on_floating_root(const floating_root<double> &item) override
    {
        if constexpr(takes_floating_roots<Sink>)
            m_sink.on_floating_root(item);
        else
            detail::count_undelivered_root(m_undelivered, item);
    }

    void on_loop(const loop_constraint<double> &item) override
    {
        if constexpr(takes_loops<Sink>)
            m_sink.on_loop(item);
        else
            ++m_undelivered.loops;
    }

    void finish() override
    {
        detail::report_undelivered(m_log, m_undelivered);
        m_sink.finish();
    }

private:
    // Borrowed: an adapter lives for the one parse it is built for, and the sink and the log outlive that parse.
    Sink &m_sink;
    log_sink &m_log;
    detail::undelivered_count m_undelivered;
};

}

#endif
