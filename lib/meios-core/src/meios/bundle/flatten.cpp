#include "meios/bundle/flatten.h"
#include "meios/bundle/packaged_model.h"

#include "meios/io/unpacked_display.h"

namespace meios
{

emit_result flatten(const model<double> &robot, source_stack &sources, std::ostream &out, log_sink &log)
{
    detail::showing_log_sink showing(sources, log);
    const detail::packaged_model packaged(robot, detail::packaged_scope::references_too, sources, showing);
    return flatten(packaged.robot(), out, showing);
}

}
