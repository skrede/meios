#ifndef HPP_GUARD_MEIOS_BUNDLE_FLATTEN_H
#define HPP_GUARD_MEIOS_BUNDLE_FLATTEN_H

#include "meios/bundle/replay.h"
#include "meios/bundle/result.h"
#include "meios/bundle/urdf_writer.h"

#include "meios/model/model.h"

#include "meios/diagnostic/log_sink.h"

#include <ostream>

namespace meios
{

// Drives the shared urdf_writer with an identity rewrite, so flattening and bundling share one serializer.
inline emit_result flatten(const model<double> &robot, std::ostream &out, log_sink &log)
{
    urdf_writer writer(out, log);
    replay(robot, writer, log);
    return writer.status();
}

}

#endif
