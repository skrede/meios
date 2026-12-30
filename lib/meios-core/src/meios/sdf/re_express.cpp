#include "walk.h"
#include "classify.h"
#include "re_express.h"
#include "rigid_pose.h"

#include "meios/records/link.h"
#include "meios/records/frame.h"
#include "meios/records/joint.h"
#include "meios/records/floating_root.h"

#include "meios/math/vector3.h"

#include "meios/xacro/xml_name.h"

#include <pugixml.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <utility>
#include <optional>
#include <string_view>

namespace meios::detail
{

namespace
{

// The frame that a pose without a relative_to is measured in, and the one that its place is expressed in.
struct placing
{
    std::size_t base;
    std::size_t reference;
};

// The offset of the model is the place of its body turned round, so that is what wrote it.
pugi::xml_node writer_of(const sdf_frame_graph &graph, std::size_t at, std::size_t reference)
{
    return graph.nodes()[graph.nodes()[at].kind == frame_kind::model ? reference : at].element;
}

template<typename Part>
bool place_part(const sdf_frame_graph &graph, const placing &at, pugi::xml_node node, Part &part, const sdf_input &in)
{
    bool ok     = true;
    part.origin = sdf_expressed(graph, sdf_base(graph, part.authored, at.base), part.authored, at.reference);
    if(!sdf_finite(part.origin))
        refuse_sdf_far_pose(node, in, ok);
    return ok;
}

template<typename Part>
bool place_parts(const sdf_frame_graph &graph, const placing &at, const std::vector<pugi::xml_node> &nodes, std::vector<Part> &parts, const sdf_input &in)
{
    bool ok = true;
    for(std::size_t one = 0; one < parts.size(); ++one)
        ok = place_part(graph, at, nodes[one], parts[one], in) && ok;
    return ok;
}

// The axis of a joint, in the frame of that joint.
vector3<double> turned_axis(const sdf_frame_graph &graph, std::size_t joint, const vector3<double> &written)
{
    const pugi::xml_node element = graph.nodes()[joint].element;
    const std::string_view named = trim_xml_space(element.child("axis").child("xyz").attribute("expressed_in").value());
    if(!sdf_uses_axis(element) || named.empty())
        return written;
    const std::size_t frame = graph.find(named).value();
    if(graph.coincident(frame) == graph.coincident(joint))
        return written;
    const rigid_pose placed = sdf_composed(sdf_inverse(graph.in_model(joint)), graph.in_model(frame));
    return sdf_unit_vector(sdf_turned(placed.turn, written));
}

}

transform<double> sdf_expressed(const sdf_frame_graph &graph, std::size_t base, const std::optional<authored_pose<double>> &written, std::size_t reference)
{
    if(graph.coincident(base) == graph.coincident(reference))
        return written ? sdf_as_written(*written) : transform<double>{};
    const rigid_pose placed = sdf_composed(sdf_inverse(graph.in_model(reference)), graph.in_model(base));
    return sdf_transform(written ? sdf_composed(placed, sdf_rigid(*written)) : placed);
}

std::optional<std::vector<frame<double>>> sdf_frame_records(const sdf_frame_graph &graph, const sdf_joint_graph &tree, const sdf_input &in)
{
    bool ok = true;
    std::vector<frame<double>> out;
    for(std::size_t at = 0; at < graph.nodes().size(); ++at)
    {
        const sdf_frame_node &node     = graph.nodes()[at];
        const std::size_t body         = graph.body(at);
        const transform<double> offset = sdf_expressed(graph, at, std::nullopt, tree.frame_of(body));
        if(!sdf_finite(offset))
            refuse_sdf_far_pose(writer_of(graph, at, tree.frame_of(body)), in, ok);
        out.push_back({std::string(node.name), node.kind, std::string(graph.nodes()[body].name), offset, node.authored, in.at(node.element)});
    }
    return ok ? std::optional(std::move(out)) : std::nullopt;
}

std::optional<std::vector<floating_root<double>>> sdf_floating_roots(const sdf_frame_graph &graph, const sdf_joint_graph &tree, const sdf_input &in)
{
    bool ok = true;
    std::vector<floating_root<double>> out;
    for(std::size_t at = 0; at < graph.nodes().size(); ++at)
    {
        const sdf_frame_node &node = graph.nodes()[at];
        if(node.kind != frame_kind::link || tree.parent_joint(at))
            continue;
        const transform<double> initial = sdf_expressed(graph, sdf_base(graph, node.authored, sdf_model_node), node.authored, graph.world());
        if(!sdf_finite(initial))
            refuse_sdf_far_pose(node.element, in, ok);
        out.push_back({std::string(node.name), initial, node.authored, in.at(node.element)});
    }
    return ok ? std::optional(std::move(out)) : std::nullopt;
}

bool place_sdf_joints(const sdf_frame_graph &graph, const sdf_joint_graph &tree, std::vector<joint<double>> &joints, const sdf_input &in)
{
    bool ok = true;
    for(joint<double> &one : joints)
    {
        const std::size_t at         = graph.find(one.name).value();
        const pugi::xml_node element = graph.nodes()[at].element;
        const std::size_t parent     = graph.body(sdf_joint_end(graph, element, "parent"));
        const std::size_t child      = sdf_joint_end(graph, element, "child");
        one.parent                   = parent == graph.world() ? sdf_world_name : graph.nodes()[parent].name;
        one.child                    = graph.nodes()[graph.body(child)].name;
        one.axis                     = turned_axis(graph, at, one.axis);
        ok                           = place_part(graph, {child, tree.frame_of(parent)}, element, one, in) && ok;
    }
    return ok;
}

bool place_sdf_parts(const sdf_frame_graph &graph, const sdf_joint_graph &tree, const std::vector<sdf_link_nodes> &nodes, std::vector<link<double>> &links, const sdf_input &in)
{
    bool ok = true;
    for(std::size_t one = 0; one < links.size(); ++one)
    {
        link<double> &held        = links[one];
        const kept_elements &kept = nodes[one].kept;
        const std::size_t node    = graph.find(held.name).value();
        const placing at{node, tree.frame_of(node)};
        ok = (!held.body || place_part(graph, at, kept.inertial, *held.body, in)) && ok;
        ok = place_parts(graph, at, kept.visuals, held.visuals, in) && ok;
        ok = place_parts(graph, at, kept.collisions, held.collisions, in) && ok;
    }
    return ok;
}

}
