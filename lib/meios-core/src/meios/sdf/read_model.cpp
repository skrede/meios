#include "walk.h"
#include "collector.h"
#include "re_express.h"
#include "sdf_detail.h"
#include "frame_graph.h"

#include "meios/urdf/urdf_detail.h"

#include "meios/records/link.h"
#include "meios/records/frame.h"

#include "meios/diagnostic/level.h"
#include "meios/diagnostic/log_sink.h"
#include "meios/diagnostic/diagnostic_code.h"

#include <pugixml.hpp>

#include <string>
#include <vector>
#include <utility>
#include <optional>

namespace meios::detail
{

namespace
{

std::optional<sdf_records> refuse_sdf(pugi::xml_node at, diagnostic_code code, const std::string &message, const sdf_input &in)
{
    bool unused = true;
    report_structural(in.ctx, in.at(at), code, message, unused);
    return std::nullopt;
}

// Goes on after a fault, as read_frames does, so that every one of the model is reported.
bool read_links(const sdf_walked &walked, std::vector<link<double>> &out, std::vector<sdf_frame_node> &nodes, const sdf_input &in)
{
    bool ok = true;
    for(const sdf_link_nodes &one : walked.links)
    {
        std::optional<link<double>> built = read_sdf_link(one, in);
        ok                                = built.has_value() && ok;
        if(!built)
            continue;
        nodes.push_back({one.link.attribute("name").value(), frame_kind::link, one.link, built->authored});
        out.push_back(std::move(*built));
    }
    return ok;
}

bool read_frames(const sdf_walked &walked, std::vector<sdf_frame_node> &nodes, const sdf_input &in)
{
    bool ok = true;
    for(const pugi::xml_node &one : walked.frames)
    {
        nodes.push_back({one.attribute("name").value(), frame_kind::explicit_frame, one, {}});
        ok = read_sdf_pose(one, nodes.back().authored, in) && ok;
    }
    return ok;
}

std::vector<pugi::xml_node> parts_of(const sdf_walked &walked)
{
    std::vector<pugi::xml_node> out;
    for(const sdf_link_nodes &one : walked.links)
    {
        out.insert(out.end(), one.kept.visuals.begin(), one.kept.visuals.end());
        out.insert(out.end(), one.kept.collisions.begin(), one.kept.collisions.end());
    }
    return out;
}

// Brings what the links hold to where their frames lead. False after a refusal, which leaves the records half done.
bool settle_frames(const sdf_walked &walked, std::vector<sdf_frame_node> nodes, sdf_records &read, const sdf_input &in)
{
    sdf_frame_graph graph(std::move(nodes));
    const std::optional<sdf_frame_edges> edges = find_sdf_edges(graph, parts_of(walked), in);
    if(!edges || !graph.resolve(*edges, in))
        return false;
    std::optional<std::vector<frame<double>>> frames = sdf_frame_records(graph, in);
    if(!place_sdf_parts(graph, walked.links, read.links, in) || !frames)
        return false;
    read.frames = std::move(*frames);
    return true;
}

void warn_free_roots(const sdf_walked &walked, const sdf_input &in)
{
    for(const sdf_link_nodes &one : walked.links)
        in.ctx.log.log(level::warn, diagnostic_code::undelivered_data, in.at(one.link),
                       "nothing holds " + sdf_named(one.link) +
                               ", so it moves freely in its model, which is not marked yet; its place in the model arrives only as written, in its frame record");
}

}

std::optional<sdf_records> read_sdf_model(pugi::xml_node root, const sdf_input &in)
{
    const sdf_walked walked = walk_sdf(root, in);
    if(!walked.ok)
        return std::nullopt;
    if(!walked.model)
        return refuse_sdf(root, diagnostic_code::missing_required_field, "<sdf> holds no <model>", in);
    sdf_records read{{walked.model.attribute("name").value(), std::nullopt}, {}, {}, {}};
    std::vector<sdf_frame_node> nodes{{"__model__", frame_kind::model, walked.model, {}}};
    bool ok = read_sdf_pose(walked.model, nodes.front().authored, in);
    if(walked.links.empty())
        return refuse_sdf(walked.model, diagnostic_code::no_links, "<model> declares no links", in);
    ok = read_links(walked, read.links, nodes, in) && ok;
    ok = read_frames(walked, nodes, in) && ok;
    if(!ok || !settle_frames(walked, std::move(nodes), read, in))
        return std::nullopt;
    warn_free_roots(walked, in);
    read.extensions = collect_sdf(walked.found, in);
    return read;
}

}
