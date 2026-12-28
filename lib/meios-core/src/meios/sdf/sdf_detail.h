#ifndef HPP_GUARD_MEIOS_SDF_SDF_DETAIL_H
#define HPP_GUARD_MEIOS_SDF_SDF_DETAIL_H

#include "meios/sdf/plugin_policy.h"

#include "meios/urdf/parse_context.h"

#include "meios/records/link.h"
#include "meios/records/extension.h"
#include "meios/records/robot_info.h"

#include "meios/detail/text_location.h"

#include "meios/diagnostic/source_location.h"

#include <pugixml.hpp>

#include <vector>
#include <optional>
#include <string_view>

namespace meios::detail
{

// What one parse borrows. The lines are indexed once, since locating a node by scanning the text again is linear each time.
struct sdf_input
{
    std::string_view text;
    const line_index &lines;
    parse_context &ctx;
    plugin_policy plugins;

    source_location at(pugi::xml_node node) const
    {
        return lines.locate(node.offset_debug(), ctx.document);
    }
};

struct sdf_records
{
    robot_info robot;
    std::vector<link<double>> links;
    std::vector<extension> extensions;
};

// Reports what the caller may lower: a repeated attribute, a second root, text after the root, a comment inside a value.
// False only when such a fault refuses at the setting of the context.
bool check_sdf_hygiene(pugi::xml_node document, const sdf_input &in);

// False when the document is not SDF of a version this library reads, which no document-validity setting admits.
bool admit_sdf_root(pugi::xml_node document, const sdf_input &in);

// Empty when anything was refused, so that a refused document reaches the sink with nothing.
std::optional<sdf_records> read_sdf_model(pugi::xml_node root, const sdf_input &in);

}

#endif
