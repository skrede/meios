#include "walk.h"
#include "re_express.h"
#include "rigid_pose.h"

#include "meios/records/link.h"

#include <pugixml.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <utility>
#include <optional>

namespace meios::detail
{

namespace
{

// The offset of the model is that of its body turned round, so the pose of the body is the one that wrote it.
pugi::xml_node writer_of(const sdf_frame_graph &graph, std::size_t at)
{
    return graph.nodes()[graph.nodes()[at].kind == frame_kind::model ? graph.body(at) : at].element;
}

template<typename Part>
bool place_parts(const sdf_frame_graph &graph, std::size_t link, const std::vector<pugi::xml_node> &nodes, std::vector<Part> &parts, const sdf_input &in)
{
    bool ok = true;
    for(std::size_t at = 0; at < parts.size(); ++at)
    {
        const std::optional<authored_pose<double>> &written = parts[at].authored;
        parts[at].origin                                    = sdf_expressed(graph, sdf_base(graph, written, link), written, link);
        if(!sdf_finite(parts[at].origin))
            refuse_sdf_far_pose(nodes[at], in, ok);
    }
    return ok;
}

}

transform<double> sdf_expressed(const sdf_frame_graph &graph, std::size_t base, const std::optional<authored_pose<double>> &written, std::size_t reference)
{
    if(graph.coincident(base) == graph.coincident(reference))
        return written ? sdf_as_written(*written) : transform<double>{};
    const rigid_pose placed = sdf_composed(sdf_inverse(graph.in_model(reference)), graph.in_model(base));
    return sdf_transform(written ? sdf_composed(placed, sdf_rigid(*written)) : placed);
}

std::optional<std::vector<frame<double>>> sdf_frame_records(const sdf_frame_graph &graph, const sdf_input &in)
{
    bool ok = true;
    std::vector<frame<double>> out;
    for(std::size_t at = 0; at < graph.nodes().size(); ++at)
    {
        const sdf_frame_node &node     = graph.nodes()[at];
        const std::size_t body         = graph.body(at);
        const transform<double> offset = sdf_expressed(graph, at, std::nullopt, body);
        if(!sdf_finite(offset))
            refuse_sdf_far_pose(writer_of(graph, at), in, ok);
        out.push_back({std::string(node.name), node.kind, std::string(graph.nodes()[body].name), offset, node.authored, in.at(node.element)});
    }
    return ok ? std::optional(std::move(out)) : std::nullopt;
}

bool place_sdf_parts(const sdf_frame_graph &graph, const std::vector<sdf_link_nodes> &nodes, std::vector<link<double>> &links, const sdf_input &in)
{
    bool ok = true;
    for(std::size_t at = 0; at < links.size(); ++at)
    {
        const std::size_t frame = graph.find(links[at].name).value();
        ok                      = place_parts(graph, frame, nodes[at].kept.visuals, links[at].visuals, in) && ok;
        ok                      = place_parts(graph, frame, nodes[at].kept.collisions, links[at].collisions, in) && ok;
    }
    return ok;
}

}
