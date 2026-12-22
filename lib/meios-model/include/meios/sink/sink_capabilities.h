#ifndef HPP_GUARD_MEIOS_MODEL_SINK_SINK_CAPABILITIES_H
#define HPP_GUARD_MEIOS_MODEL_SINK_SINK_CAPABILITIES_H

#include "meios/sink/model_sink.h"

#include "meios/records/frame.h"
#include "meios/records/extension.h"
#include "meios/records/floating_root.h"
#include "meios/records/loop_constraint.h"

namespace meios
{

template <typename S, typename Scalar = double>
concept takes_frames = model_sink<S, Scalar> && requires(S &sink, const frame<Scalar> &item)
{
    { sink.on_frame(item) };
};

template <typename S, typename Scalar = double>
concept takes_extensions = model_sink<S, Scalar> && requires(S &sink, const extension &item)
{
    { sink.on_extension(item) };
};

template <typename S, typename Scalar = double>
concept takes_floating_roots = model_sink<S, Scalar> && requires(S &sink, const floating_root<Scalar> &item)
{
    { sink.on_floating_root(item) };
};

template <typename S, typename Scalar = double>
concept takes_loops = model_sink<S, Scalar> && requires(S &sink, const loop_constraint<Scalar> &item)
{
    { sink.on_loop(item) };
};

}

#endif
