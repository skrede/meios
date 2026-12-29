#include "re_express.h"
#include "rigid_pose.h"

#include "meios/urdf/urdf_detail.h"

#include "meios/diagnostic/diagnostic_code.h"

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
void refuse_place(const sdf_frame_graph &graph, std::size_t at, const sdf_input &in, bool &ok)
{
    const sdf_frame_node &node = graph.nodes()[graph.nodes()[at].kind == frame_kind::model ? graph.body(at) : at];
    report_structural(in.ctx, node.authored ? node.authored->loc : in.at(node.element), diagnostic_code::malformed_pose,
                      "the pose of '" + std::string(node.name) + "' leads to a place too far away for a number", ok);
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
            refuse_place(graph, at, in, ok);
        out.push_back({std::string(node.name), node.kind, std::string(graph.nodes()[body].name), offset, node.authored, in.at(node.element)});
    }
    return ok ? std::optional(std::move(out)) : std::nullopt;
}

}
