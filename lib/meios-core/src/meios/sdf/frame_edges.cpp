#include "walk.h"
#include "classify.h"
#include "frame_graph.h"

#include "meios/urdf/urdf_detail.h"

#include "meios/records/frame.h"
#include "meios/records/authored_pose.h"

#include "meios/xacro/xml_name.h"

#include "meios/detail/foreign_capture.h"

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

// Empty where one of the graph has the name.
std::string missing_frame(const sdf_frame_graph &graph, const std::string &name)
{
    if(graph.find(name))
        return {};
    return name == sdf_world_name ? "'world' is no frame of a model" : "no frame of the model is named '" + name + "'";
}

// Only a <parent> is the world here, since the reader of a joint refuses a <child> that is.
bool check_end(const sdf_frame_graph &graph, pugi::xml_node end, const sdf_input &in)
{
    bool ok                = true;
    const std::string name = element_text(end);
    if(const std::string fault = missing_frame(graph, name); name != sdf_world_name && !fault.empty())
        report_structural(in.ctx, in.at(end), diagnostic_code::unknown_frame, '<' + std::string(end.name()) + "> of " + sdf_named(end.parent()) + " is refused: " + fault, ok);
    return ok;
}

// The attribute in which a pose, an axis or a named frame names another frame.
pugi::xml_attribute reference_of(pugi::xml_node writer)
{
    const std::string_view kind = writer.name();
    return writer.attribute(kind == "pose" ? "relative_to" : kind == "xyz" ? "expressed_in" : "attached_to");
}

std::string purpose_of(pugi::xml_node writer)
{
    const std::string_view kind = writer.name();
    if(kind == "pose")
        return "it places " + sdf_placed(writer.parent()) + ", and ";
    return kind == "xyz" ? "it directs the axis of " + sdf_named(writer.parent().parent()) + ", and " : std::string();
}

// A pose, an axis, a named frame or an end of a joint, each of which may name another frame.
bool check_reference(const sdf_frame_graph &graph, pugi::xml_node writer, const sdf_input &in)
{
    if(writer.name() == std::string_view("parent") || writer.name() == std::string_view("child"))
        return check_end(graph, writer, in);
    const pugi::xml_attribute written = reference_of(writer);
    const std::string name(trim_xml_space(written.value()));
    const std::string missing = name.empty() ? name : missing_frame(graph, name);
    bool ok                   = true;
    if(!missing.empty())
        refuse_sdf_attribute(writer, written, diagnostic_code::unknown_frame, purpose_of(writer) + missing, in, ok);
    return ok;
}

// In document order, which is not that of the elements: a pose may stand after the visuals of its link.
std::vector<pugi::xml_node> writers_of(const sdf_frame_graph &graph, const std::vector<pugi::xml_node> &parts)
{
    std::vector<pugi::xml_node> writers;
    for(const sdf_frame_node &one : graph.nodes())
    {
        writers.push_back(one.element.child("pose"));
        if(one.kind == frame_kind::explicit_frame)
            writers.push_back(one.element);
        if(one.kind == frame_kind::joint)
            writers.insert(writers.end(), {one.element.child("parent"), one.element.child("child")});
        if(one.kind == frame_kind::joint && sdf_uses_axis(one.element))
            writers.push_back(one.element.child("axis").child("xyz"));
    }
    for(const pugi::xml_node &one : parts)
        writers.push_back(one.child("pose"));
    std::ranges::sort(writers, {}, &pugi::xml_node::offset_debug);
    return writers;
}

sdf_frame_edge attachment_of(const sdf_frame_graph &graph, const sdf_frame_node &node)
{
    if(node.kind == frame_kind::link)
        return {std::nullopt, node.element, {}};
    if(node.kind == frame_kind::joint)
        return {sdf_joint_end(graph, node.element, "child"), node.element.child("child"), {}};
    const pugi::xml_attribute written = node.element.attribute("attached_to");
    const std::string_view name       = trim_xml_space(written.value());
    return {name.empty() ? sdf_model_node : graph.find(name).value(), node.element, written};
}

// Without a relative_to, the pose of a frame or a joint is measured in the one it is attached to.
sdf_frame_edge measure_of(const sdf_frame_graph &graph, const sdf_frame_node &node, const sdf_frame_edge &attached)
{
    const std::size_t base    = sdf_base(graph, node.authored, attached.to.value_or(sdf_model_node));
    const pugi::xml_node pose = node.element.child("pose");
    if(node.authored && !node.authored->relative_to.empty())
        return {base, pose, pose.attribute("relative_to")};
    return {base, attached.element, attached.attribute};
}

sdf_frame_edges edges_of(const sdf_frame_graph &graph, std::size_t canonical)
{
    const std::vector<sdf_frame_node> &nodes = graph.nodes();
    const pugi::xml_node model               = nodes[sdf_model_node].element;
    sdf_frame_edges out{{{std::nullopt, model, {}}}, {{canonical, model, model.attribute("canonical_link")}}};
    for(std::size_t at = sdf_model_node + 1; at < nodes.size(); ++at)
    {
        out.attached.push_back(attachment_of(graph, nodes[at]));
        out.measured.push_back(measure_of(graph, nodes[at], out.attached.back()));
    }
    return out;
}

}

std::optional<sdf_frame_edges> find_sdf_edges(const sdf_frame_graph &graph, const std::vector<pugi::xml_node> &parts, const sdf_input &in)
{
    const std::optional<std::size_t> canonical = canonical_link(graph, in);
    bool ok                                    = canonical.has_value();
    for(const pugi::xml_node &writer : writers_of(graph, parts))
        ok = check_reference(graph, writer, in) && ok;
    return ok ? std::optional(edges_of(graph, *canonical)) : std::nullopt;
}

std::size_t sdf_base(const sdf_frame_graph &graph, const std::optional<authored_pose<double>> &written, std::size_t otherwise)
{
    return written && !written->relative_to.empty() ? graph.find(written->relative_to).value() : otherwise;
}

std::size_t sdf_joint_end(const sdf_frame_graph &graph, pugi::xml_node joint, const char *end)
{
    const std::string name = element_text(joint.child(end));
    return name == sdf_world_name ? graph.world() : graph.find(name).value();
}

}
