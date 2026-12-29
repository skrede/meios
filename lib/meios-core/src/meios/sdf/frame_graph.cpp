#include "walk.h"
#include "frame_graph.h"

#include "meios/urdf/urdf_detail.h"

#include "meios/diagnostic/diagnostic_code.h"

#include <pugixml.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <utility>
#include <optional>
#include <algorithm>
#include <string_view>

namespace meios::detail
{

namespace
{

constexpr std::size_t most_named = 8;

using ring = std::vector<std::size_t>;

struct followed
{
    // Each node comes after the one its edge leads to, unless they are on a ring.
    std::vector<std::size_t> order;
    std::vector<ring> rings;
};

// The chains are as long as the document likes, so none is followed twice, and none by recursion.
followed outward(const std::vector<sdf_frame_edge> &edges)
{
    followed out;
    std::vector<std::size_t> chain;
    std::vector<bool> met(edges.size(), false);
    for(std::size_t start = 0; start < edges.size(); ++start)
    {
        std::optional<std::size_t> at = start;
        for(; at && !met[*at]; at = edges[*at].to)
        {
            met[*at] = true;
            chain.push_back(*at);
        }
        const auto closed = at ? std::ranges::find(chain, *at) : chain.end();
        if(closed != chain.end())
            out.rings.emplace_back(closed, chain.end());
        out.order.insert(out.order.end(), chain.rbegin(), chain.rend());
        chain.clear();
    }
    return out;
}

std::string ring_text(const std::vector<sdf_frame_node> &nodes, const ring &members, const std::string &relation)
{
    std::string text = '\'' + std::string(nodes[members.front()].name) + "' is " + relation + " itself";
    for(std::size_t at = 1; at < std::min(members.size(), most_named); ++at)
        text += (at == 1 ? ", by way of '" : ", '") + std::string(nodes[members[at]].name) + '\'';
    return members.size() > most_named ? text + " and " + std::to_string(members.size() - most_named) + " more" : text;
}

void refuse_ring(const sdf_frame_edge &last, const std::string &text, const sdf_input &in, bool &ok)
{
    if(last.attribute)
        return refuse_sdf_attribute(last.element, last.attribute, diagnostic_code::frame_cycle, text, in, ok);
    const std::string place = '<' + std::string(last.element.name()) + "> of " + sdf_named(last.element.parent());
    report_structural(in.ctx, in.at(last.element), diagnostic_code::frame_cycle, place + " is refused: " + text, ok);
}

// Reports each ring once, at its last member in the document, and the rings in document order. False where there is one.
bool check_rings(const std::vector<sdf_frame_node> &nodes, const std::vector<sdf_frame_edge> &edges, std::vector<ring> rings, const std::string &relation, const sdf_input &in)
{
    const auto offset = [&edges](std::size_t at) { return edges[at].element.offset_debug(); };
    for(ring &one : rings)
        std::ranges::rotate(one, std::ranges::max_element(one, {}, offset));
    std::ranges::sort(rings, {}, [&offset](const ring &one) { return offset(one.front()); });
    bool ok = true;
    for(const ring &one : rings)
        refuse_ring(edges[one.front()], ring_text(nodes, one, relation), in, ok);
    return ok;
}

bool is_identity(const authored_pose<double> &written)
{
    const auto [shift, turn] = sdf_as_written(written);
    return shift.x == 0.0 && shift.y == 0.0 && shift.z == 0.0 && turn.roll == 0.0 && turn.pitch == 0.0 && turn.yaw == 0.0;
}

}

sdf_frame_graph::sdf_frame_graph(std::vector<sdf_frame_node> nodes)
        : m_body(nodes.size() + 1, sdf_model_node)
        , m_in_model(nodes.size() + 1, sdf_identity_pose())
        , m_nodes(std::move(nodes))
        , m_coincident(m_nodes.size() + 1, sdf_model_node)
        , m_names()
{
    for(std::size_t at = 0; at < m_nodes.size(); ++at)
        m_names.emplace(m_nodes[at].name, at);
}

const std::vector<sdf_frame_node> &sdf_frame_graph::nodes() const
{
    return m_nodes;
}

std::optional<std::size_t> sdf_frame_graph::find(std::string_view name) const
{
    const auto found = m_names.find(name);
    return found == m_names.end() ? std::nullopt : std::optional(found->second);
}

std::size_t sdf_frame_graph::world() const
{
    return m_nodes.size();
}

bool sdf_frame_graph::resolve(const sdf_frame_edges &edges, const sdf_input &in)
{
    const followed attachments = outward(edges.attached);
    if(!check_rings(m_nodes, edges.attached, attachments.rings, "attached to", in))
        return false;
    const followed poses = outward(edges.measured);
    if(!check_rings(m_nodes, edges.measured, poses.rings, "measured in", in))
        return false;
    for(const std::size_t at : attachments.order)
        m_body[at] = edges.attached[at].to ? m_body[*edges.attached[at].to] : at;
    for(const std::size_t at : poses.order)
        measure(at, edges.measured[at].to.value_or(at));
    place_world();
    return check_reach(edges.measured, in);
}

const rigid_pose &sdf_frame_graph::in_model(std::size_t at) const
{
    return m_in_model[at];
}

std::size_t sdf_frame_graph::body(std::size_t at) const
{
    return m_body[at];
}

std::size_t sdf_frame_graph::coincident(std::size_t at) const
{
    return m_coincident[at];
}

void sdf_frame_graph::place_world()
{
    const std::optional<authored_pose<double>> &written = m_nodes[sdf_model_node].authored;
    m_body[world()]                                     = world();
    if(!written || is_identity(*written))
        return;
    m_in_model[world()]   = sdf_inverse(sdf_rigid(*written));
    m_coincident[world()] = world();
}

// The model keeps the identity whatever pose is written for it: that one places the world.
void sdf_frame_graph::measure(std::size_t at, std::size_t base)
{
    const std::optional<authored_pose<double>> &written = m_nodes[at].authored;
    const bool moved                                    = base != at && written && !is_identity(*written);
    m_in_model[at]                                      = moved ? sdf_composed(m_in_model[base], sdf_rigid(*written)) : m_in_model[base];
    m_coincident[at]                                    = moved ? at : m_coincident[base];
}

// Reports the pose that leads too far away, and none that is measured from there.
bool sdf_frame_graph::check_reach(const std::vector<sdf_frame_edge> &edges, const sdf_input &in) const
{
    const auto reached = [this](std::size_t at) { return sdf_finite(sdf_transform(m_in_model[at])); };
    bool ok            = true;
    for(std::size_t at = 0; at < m_nodes.size(); ++at)
        if(!reached(at) && reached(edges[at].to.value_or(at)))
            refuse_sdf_far_pose(m_nodes[at].element, in, ok);
    return ok;
}

void refuse_sdf_far_pose(pugi::xml_node owner, const sdf_input &in, bool &ok)
{
    const pugi::xml_node pose = owner.child("pose");
    report_structural(in.ctx, in.at(pose ? pose : owner), diagnostic_code::malformed_pose, "the pose of " + sdf_placed(owner) + " leads to a place too far away for a number", ok);
}

}
