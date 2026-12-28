#include "walk.h"

#include "meios/urdf/urdf_detail.h"

#include "meios/diagnostic/level.h"
#include "meios/diagnostic/log_sink.h"
#include "meios/diagnostic/diagnostic_code.h"

#include <pugixml.hpp>

namespace meios::detail
{

bool settle_sdf_plugin(pugi::xml_node plugin, const sdf_input &in)
{
    bool ok = true;
    if(in.plugins == plugin_policy::refuse)
    {
        report_structural(in.ctx, in.at(plugin), diagnostic_code::plugin_refused,
                          sdf_placed(plugin) + " is refused: it names code to load, which this reader never does; plugin_policy::drop reads the document without it", ok);
        return ok;
    }
    in.ctx.log.log(level::warn, diagnostic_code::plugin_dropped, in.at(plugin), "dropping " + sdf_placed(plugin));
    // Leaves a node in its place, so that a value the plugin split still counts as split.
    plugin.parent().insert_child_before(pugi::node_pi, plugin);
    plugin.parent().remove_child(plugin);
    return ok;
}

}
