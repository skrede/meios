#include "extension_detail.h"

#include "meios/bundle/urdf_writer.h"

#include "meios/records/extension.h"
#include "meios/records/floating_root.h"
#include "meios/records/loop_constraint.h"

#include "meios/diagnostic/level.h"
#include "meios/diagnostic/log_sink.h"
#include "meios/diagnostic/diagnostic_code.h"
#include "meios/diagnostic/source_location.h"

#include <string>

namespace meios
{

namespace
{

source_location located(const source_location &loc, const std::string &bundle_name)
{
    return loc.file.empty() ? source_location{ bundle_name, 0, 0 } : loc;
}

}

void urdf_writer::on_floating_root(const floating_root<double> &item)
{
    m_log.log(level::error, diagnostic_code::unwritable_model, item.origin_loc.value_or(source_location{ m_bundle_name, 0, 0 }),
              "link '" + item.link + "' floats freely, and URDF cannot hold its place in the world");
    m_result.status = emit_status::unwritable;
}

// A closing joint has been refused where it arrived, and its constraint is no second fault.
void urdf_writer::on_loop(const loop_constraint<double> &item)
{
    if(m_closing.contains(item.joint))
        return;
    m_log.log(level::error, diagnostic_code::unwritable_model, source_location{ m_bundle_name, 0, 0 },
              "a loop joins link '" + item.parent + "' to link '" + item.child + "', and URDF cannot hold one");
    m_result.status = emit_status::unwritable;
}

void urdf_writer::refuse(const extension &item, const std::string &reason)
{
    m_log.log(level::error, diagnostic_code::unwritable_model, located(item.loc, m_bundle_name),
              "cannot write the extension " + detail::describe_extension(item) + ": " + reason);
    m_result.status = emit_status::unwritable;
}

void urdf_writer::warn_unplaced(const extension &item)
{
    m_log.log(level::warn, diagnostic_code::unwritable_model, located(item.loc, m_bundle_name),
              "skipping the extension " + detail::describe_extension(item) + " at "
                  + detail::describe_anchor(item.anchor) + ": no element of the written file reads back at that anchor");
}

}
