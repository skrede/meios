#ifndef HPP_GUARD_MEIOS_MODEL_SINK_DETAIL_EMIT_ON_SUCCESS_H
#define HPP_GUARD_MEIOS_MODEL_SINK_DETAIL_EMIT_ON_SUCCESS_H

#include "meios/sink/model_sink.h"
#include "meios/sink/replay_model.h"

#include "meios/load/load_result.h"

#include "meios/diagnostic/log_sink.h"
#include "meios/diagnostic/load_error.h"
#include "meios/diagnostic/completeness.h"
#include "meios/diagnostic/capturing_log_sink.h"
#include "meios/diagnostic/captured_diagnostic.h"

#include "meios/expected.h"

#include <vector>
#include <utility>
#include <iterator>

namespace meios::detail
{

// The sink is reached only on the success arm, and a replay that refuses has not called it, the whole atomicity guarantee:
// a consumer needs no rollback.
template <typename Sink>
    requires model_sink<Sink>
load_summary emit_on_success(expected<load_result, load_error> loaded, Sink &sink, log_sink &log)
{
    if(!loaded)
        return load_summary{ std::move(loaded.error().diagnostics), completeness::none };
    capturing_log_sink capture{ log };
    const bool delivered = replay_model(loaded->robot, sink, capture);
    std::vector<captured_diagnostic> undelivered = capture.records();
    loaded->diagnostics.insert(loaded->diagnostics.end(), std::make_move_iterator(undelivered.begin()),
                               std::make_move_iterator(undelivered.end()));
    return load_summary{ std::move(loaded->diagnostics), delivered ? loaded->claims : completeness::none };
}

}

#endif
