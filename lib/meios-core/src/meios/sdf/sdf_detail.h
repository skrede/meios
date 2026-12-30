#ifndef HPP_GUARD_MEIOS_SDF_SDF_DETAIL_H
#define HPP_GUARD_MEIOS_SDF_SDF_DETAIL_H

#include "meios/sdf/plugin_policy.h"

#include "meios/urdf/parse_context.h"

#include "meios/records/link.h"
#include "meios/records/frame.h"
#include "meios/records/joint.h"
#include "meios/records/visual.h"
#include "meios/records/surface.h"
#include "meios/records/geometry.h"
#include "meios/records/inertial.h"
#include "meios/records/material.h"
#include "meios/records/collision.h"
#include "meios/records/extension.h"
#include "meios/records/robot_info.h"
#include "meios/records/authored_pose.h"
#include "meios/records/floating_root.h"
#include "meios/records/loop_constraint.h"

#include "meios/detail/text_location.h"

#include "meios/diagnostic/diagnostic_code.h"
#include "meios/diagnostic/source_location.h"

#include <pugixml.hpp>

#include <span>
#include <string>
#include <vector>
#include <cstdint>
#include <optional>
#include <string_view>

namespace meios::detail
{

struct sdf_link_nodes;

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
    std::vector<joint<double>> joints;
    std::vector<frame<double>> frames;
    std::vector<extension> extensions;
    std::vector<floating_root<double>> floating_roots;
    std::vector<loop_constraint<double>> loops;
};

// Reports what the caller may lower: a repeated attribute, a second root, text after the root, a comment inside a value.
// False only when such a fault refuses at the setting of the context.
bool check_sdf_hygiene(pugi::xml_node document, const sdf_input &in);

// False when the document is not SDF of a version this library reads, which no document-validity setting admits.
bool admit_sdf_root(pugi::xml_node document, const sdf_input &in);

// Empty when anything was refused, so that a refused document reaches the sink with nothing.
std::optional<sdf_records> read_sdf_model(pugi::xml_node root, const sdf_input &in);

// Empty when anything the link holds was refused, after every fault of it was reported.
std::optional<link<double>> read_sdf_link(const sdf_link_nodes &nodes, const sdf_input &in);

std::optional<inertial<double>> read_sdf_inertial(pugi::xml_node node, const std::string &link_name, const sdf_input &in);

std::optional<visual<double>> read_sdf_visual(pugi::xml_node node, const sdf_input &in);

std::optional<collision<double>> read_sdf_collision(pugi::xml_node node, const sdf_input &in);

// For an owner that was kept for its shape.
std::optional<geometry<double>> read_sdf_geometry(pugi::xml_node owner, const sdf_input &in);

// Sets only what the document writes. False after a refusal.
bool read_sdf_material(pugi::xml_node visual, std::optional<material<double>> &out, const sdf_input &in);

// A friction engine that is written without a value is set and empty. False after a refusal.
bool read_sdf_surface(pugi::xml_node collision, std::optional<surface<double>> &out, const sdf_input &in);

// Leaves out empty where no pose is written. False after a refusal.
bool read_sdf_pose(pugi::xml_node owner, std::optional<authored_pose<double>> &out, const sdf_input &in);

enum class sdf_outcome : std::uint8_t
{
    absent,
    read,
    refused
};

// Reads as many numbers as out holds from the text of a child. A child that is blank is absent, like one that is not
// there, and leaves out alone.
sdf_outcome read_sdf_value(pugi::xml_node parent, const char *name, std::span<double> out, const sdf_input &in);

// An absent value refuses too: the default the specification states is not what the document says.
bool require_sdf_value(pugi::xml_node parent, const char *name, std::span<double> out, const sdf_input &in);

// The trimmed text of a child, or nothing after a refusal, which carries the given code when the text is split.
std::optional<std::string> require_sdf_text(pugi::xml_node parent, const char *name, diagnostic_code split, const sdf_input &in);

// Whether something other than a comment stands between two pieces of the text. A comment was judged before, at the
// caller's setting.
bool splits_sdf_text(pugi::xml_node element);

// Refuses text that is split so: joined, the pieces could be a number nobody wrote.
bool check_sdf_text_whole(pugi::xml_node element, diagnostic_code code, const sdf_input &in);

}

#endif
