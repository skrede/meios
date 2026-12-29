#include "walk.h"
#include "read_joint.h"

#include "meios/urdf/urdf_detail.h"

#include "meios/records/joint.h"

#include "meios/xacro/xml_name.h"

#include "meios/diagnostic/diagnostic_code.h"

#include <pugixml.hpp>

#include <string>
#include <optional>
#include <string_view>

namespace meios::detail
{

namespace
{

// The walk refused the other types that the format lists.
std::optional<joint_kind> read_kind(pugi::xml_node node, const sdf_input &in)
{
    const std::string type(trim_xml_space(node.attribute("type").value()));
    if(type == "fixed")
        return joint_kind::fixed;
    if(type == "ball")
        return joint_kind::ball;
    bool ok = true;
    if(type.empty())
        report_structural(in.ctx, in.at(node), diagnostic_code::missing_joint_type, sdf_named(node) + " declares no type", ok);
    else
        report_structural(in.ctx, in.at(node), diagnostic_code::unknown_joint_type, sdf_named(node) + " has the type '" + type + "', which the format does not have", ok);
    return std::nullopt;
}

bool check_end(pugi::xml_node node, const char *end, std::string_view world_fault, const sdf_input &in)
{
    const std::optional<std::string> name = require_sdf_text(node, end, diagnostic_code::unknown_frame, in);
    bool ok                               = name.has_value();
    if(name == "world")
        report_structural(in.ctx, in.at(node.child(end)), diagnostic_code::unsupported_construct,
                          "the <" + std::string(end) + "> of " + sdf_named(node) + " is the world, " + std::string(world_fault), ok);
    return ok;
}

}

std::optional<joint<double>> read_sdf_joint(pugi::xml_node node, const sdf_input &in)
{
    joint<double> out{};
    out.name                             = node.attribute("name").value();
    out.origin_loc                       = in.at(node);
    const std::optional<joint_kind> kind = read_kind(node, in);
    out.kind                             = kind.value_or(joint_kind::fixed);
    bool ok                              = kind.has_value();
    ok                                   = check_end(node, "parent", "and a joint to the world is not read yet", in) && ok;
    ok                                   = check_end(node, "child", "which no joint can hold", in) && ok;
    ok                                   = read_sdf_pose(node, out.authored, in) && ok;
    return ok ? std::optional(out) : std::nullopt;
}

}
