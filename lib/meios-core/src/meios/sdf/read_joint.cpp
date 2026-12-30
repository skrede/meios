#include "walk.h"
#include "classify.h"
#include "loop_mark.h"
#include "read_axis.h"
#include "read_joint.h"

#include "meios/urdf/urdf_detail.h"

#include "meios/records/joint.h"

#include "meios/xacro/xml_name.h"

#include "meios/diagnostic/diagnostic_code.h"

#include <pugixml.hpp>

#include <string>
#include <iterator>
#include <optional>
#include <algorithm>
#include <string_view>

namespace meios::detail
{

namespace
{

struct named_kind
{
    std::string_view type;
    joint_kind kind;
};

constexpr named_kind kinds[] = {
        {"ball", joint_kind::ball}, {"fixed", joint_kind::fixed}, {"revolute", joint_kind::revolute}, {"prismatic", joint_kind::prismatic}, {"continuous", joint_kind::continuous},
};

std::string_view type_of(pugi::xml_node joint)
{
    return trim_xml_space(joint.attribute("type").value());
}

// The walk refused the other types that the format lists.
std::optional<joint_kind> read_kind(pugi::xml_node node, const sdf_input &in)
{
    if(const std::optional<joint_kind> kind = sdf_joint_kind(node))
        return kind;
    const std::string type(type_of(node));
    bool ok = true;
    if(type.empty())
        report_structural(in.ctx, in.at(node), diagnostic_code::missing_joint_type, sdf_named(node) + " declares no type", ok);
    else
        report_structural(in.ctx, in.at(node), diagnostic_code::unknown_joint_type, sdf_named(node) + " has the type '" + type + "', which the format does not have", ok);
    return std::nullopt;
}

bool check_child(pugi::xml_node node, const sdf_input &in)
{
    const std::optional<std::string> name = require_sdf_text(node, "child", diagnostic_code::unknown_frame, in);
    bool ok                               = name.has_value();
    if(name == "world")
        report_structural(in.ctx, in.at(node.child("child")), diagnostic_code::unsupported_construct, "the <child> of " + sdf_named(node) + " is the world, which no joint can hold",
                          ok);
    return ok;
}

}

std::optional<joint_kind> sdf_joint_kind(pugi::xml_node joint)
{
    const auto found = std::ranges::find(kinds, type_of(joint), &named_kind::type);
    return found == std::ranges::end(kinds) ? std::nullopt : std::optional(found->kind);
}

std::optional<joint<double>> read_sdf_joint(pugi::xml_node node, const sdf_input &in)
{
    joint<double> out{};
    out.name                             = node.attribute("name").value();
    out.origin_loc                       = in.at(node);
    const std::optional<joint_kind> kind = read_kind(node, in);
    out.kind                             = kind.value_or(joint_kind::fixed);
    bool ok                              = kind.has_value();
    ok                                   = require_sdf_text(node, "parent", diagnostic_code::unknown_frame, in).has_value() && ok;
    ok                                   = check_child(node, in) && ok;
    ok                                   = (!kind || !sdf_uses_axis(node) || read_sdf_axis(node, out, in)) && ok;
    ok                                   = read_sdf_pose(node, out.authored, in) && ok;
    ok                                   = check_sdf_loop_mark(node, in) && ok;
    return ok ? std::optional(out) : std::nullopt;
}

}
