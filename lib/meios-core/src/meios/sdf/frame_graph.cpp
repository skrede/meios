#include "walk.h"
#include "frame_graph.h"

#include "meios/xacro/xml_name.h"

#include "meios/diagnostic/diagnostic_code.h"

#include <pugixml.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <numeric>
#include <utility>
#include <optional>
#include <algorithm>
#include <string_view>

namespace meios::detail
{

namespace
{

constexpr std::size_t the_model = 0;

// Orders the nodes so that each comes after the one its edge leads to. An edge to the node itself ends a chain. The chains
// are as long as the document likes, so none is followed twice, and none by recursion.
std::vector<std::size_t> outward(const std::vector<std::size_t> &edges)
{
    std::vector<std::size_t> order;
    std::vector<std::size_t> chain;
    std::vector<bool> met(edges.size(), false);
    for(std::size_t start = 0; start < edges.size(); ++start)
    {
        for(std::size_t at = start; !met[at]; at = edges[at])
        {
            met[at] = true;
            chain.push_back(at);
        }
        order.insert(order.end(), chain.rbegin(), chain.rend());
        chain.clear();
    }
    return order;
}

bool is_identity(const authored_pose<double> &written)
{
    const auto [shift, turn] = sdf_as_written(written);
    return shift.x == 0.0 && shift.y == 0.0 && shift.z == 0.0 && turn.roll == 0.0 && turn.pitch == 0.0 && turn.yaw == 0.0;
}

// Empty after a refusal. A frame that is no link cannot be the body of the model, whatever it is named.
std::optional<std::size_t> canonical_link(const sdf_frame_graph &graph, const sdf_input &in)
{
    const std::vector<sdf_frame_node> &nodes = graph.nodes();
    const pugi::xml_node model               = nodes[the_model].element;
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

}

sdf_frame_graph::sdf_frame_graph(std::vector<sdf_frame_node> nodes)
        : m_body(nodes.size(), the_model)
        , m_in_model(nodes.size(), sdf_identity_pose())
        , m_nodes(std::move(nodes))
        , m_coincident(m_nodes.size(), the_model)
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

bool sdf_frame_graph::resolve(const sdf_input &in)
{
    const std::optional<std::size_t> canonical = canonical_link(*this, in);
    if(!canonical)
        return false;
    std::vector<std::size_t> attached(m_nodes.size());
    std::iota(attached.begin(), attached.end(), std::size_t{0});
    attached[the_model] = *canonical;
    attach(attached);
    measure(std::vector<std::size_t>(m_nodes.size(), the_model));
    return true;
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

void sdf_frame_graph::attach(const std::vector<std::size_t> &edges)
{
    for(const std::size_t at : outward(edges))
        m_body[at] = edges[at] == at ? at : m_body[edges[at]];
}

// The model keeps the identity whatever pose is written for it: that one places it in the world.
void sdf_frame_graph::measure(const std::vector<std::size_t> &edges)
{
    for(const std::size_t at : outward(edges))
    {
        const std::size_t base                              = edges[at];
        const std::optional<authored_pose<double>> &written = m_nodes[at].authored;
        const bool moved                                    = base != at && written && !is_identity(*written);
        m_in_model[at]                                      = moved ? sdf_composed(m_in_model[base], sdf_rigid(*written)) : m_in_model[base];
        m_coincident[at]                                    = moved ? at : m_coincident[base];
    }
}

}
