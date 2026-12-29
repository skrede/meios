#include "walk.h"
#include "frame_graph.h"

#include "meios/records/frame.h"
#include "meios/records/authored_pose.h"

#include "meios/xacro/xml_name.h"

#include "meios/diagnostic/diagnostic_code.h"

#include <pugixml.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <optional>
#include <algorithm>
#include <string_view>

namespace meios::detail
{

namespace
{

// Empty after a refusal. A frame that is no link cannot be the body of the model, whatever it is named.
std::optional<std::size_t> canonical_link(const sdf_frame_graph &graph, const sdf_input &in)
{
    const std::vector<sdf_frame_node> &nodes = graph.nodes();
    const pugi::xml_node model               = nodes[sdf_model_node].element;
    const pugi::xml_attribute written        = model.attribute("canonical_link");
    const std::string_view name              = trim_xml_space(written.value());
    if(name.empty())
        return static_cast<std::size_t>(std::ranges::find(nodes, frame_kind::link, &sdf_frame_node::kind) - nodes.begin());
    const std::optional<std::size_t> found = graph.find(name);
    if(found && nodes[*found].kind == frame_kind::link)
        return found;
    bool unused = true;
    refuse_sdf_attribute(model, written, diagnostic_code::unknown_frame, "no link of the model is named '" + std::string(name) + "'", in, unused);
    return std::nullopt;
}

bool check_reference(const sdf_frame_graph &graph, pugi::xml_node pose, const sdf_input &in)
{
    const pugi::xml_attribute written = pose.attribute("relative_to");
    const std::string name(trim_xml_space(written.value()));
    if(name.empty() || graph.find(name))
        return true;
    bool ok                   = true;
    const std::string missing = name == "world" ? "'world' is no frame of a model" : "no frame of the model is named '" + name + "'";
    refuse_sdf_attribute(pose, written, diagnostic_code::unknown_frame, "it places " + sdf_placed(pose.parent()) + ", and " + missing, in, ok);
    return ok;
}

// In document order, which is not that of the elements: a pose may stand after the visuals of its link.
std::vector<pugi::xml_node> poses_of(const sdf_frame_graph &graph, const std::vector<pugi::xml_node> &parts)
{
    std::vector<pugi::xml_node> poses;
    for(const sdf_frame_node &one : graph.nodes())
        poses.push_back(one.element.child("pose"));
    for(const pugi::xml_node &one : parts)
        poses.push_back(one.child("pose"));
    std::ranges::sort(poses, {}, &pugi::xml_node::offset_debug);
    return poses;
}

sdf_frame_edges edges_of(const sdf_frame_graph &graph, std::size_t canonical)
{
    const std::vector<sdf_frame_node> &nodes = graph.nodes();
    const pugi::xml_node model               = nodes[sdf_model_node].element;
    sdf_frame_edges out{{{std::nullopt, model, {}}}, {{canonical, model, model.attribute("canonical_link")}}};
    for(std::size_t at = sdf_model_node + 1; at < nodes.size(); ++at)
    {
        const pugi::xml_node pose = nodes[at].element.child("pose");
        out.measured.push_back({sdf_base(graph, nodes[at].authored, sdf_model_node), pose, pose.attribute("relative_to")});
        out.attached.push_back({std::nullopt, nodes[at].element, {}});
    }
    return out;
}

}

std::optional<sdf_frame_edges> find_sdf_edges(const sdf_frame_graph &graph, const std::vector<pugi::xml_node> &parts, const sdf_input &in)
{
    const std::optional<std::size_t> canonical = canonical_link(graph, in);
    bool ok                                    = canonical.has_value();
    for(const pugi::xml_node &pose : poses_of(graph, parts))
        ok = check_reference(graph, pose, in) && ok;
    return ok ? std::optional(edges_of(graph, *canonical)) : std::nullopt;
}

std::size_t sdf_base(const sdf_frame_graph &graph, const std::optional<authored_pose<double>> &written, std::size_t otherwise)
{
    return written && !written->relative_to.empty() ? graph.find(written->relative_to).value() : otherwise;
}

}
