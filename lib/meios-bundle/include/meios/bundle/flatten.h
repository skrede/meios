#ifndef HPP_GUARD_MEIOS_BUNDLE_FLATTEN_H
#define HPP_GUARD_MEIOS_BUNDLE_FLATTEN_H

#include "meios/bundle/replay.h"
#include "meios/bundle/result.h"
#include "meios/bundle/urdf_writer.h"

#include "meios/model/model.h"

#include "meios/io/source_stack.h"

#include "meios/diagnostic/log_sink.h"

#include <ostream>

namespace meios
{

// Writes a file a layer unpacked, as a zip source does, as package://, so the document loads again with the same sources.
emit_result flatten(const model<double> &robot, source_stack &sources, std::ostream &out, log_sink &log);

// Drives the shared urdf_writer with an identity rewrite, so flattening and bundling share one serializer. A model holding
// a reference only an unpacked archive answers is refused as unwritable; the overload taking the sources writes it.
inline emit_result flatten(const model<double> &robot, std::ostream &out, log_sink &log)
{
    urdf_writer writer(out, log);
    replay(robot, writer, log);
    return writer.status();
}

}

#endif
