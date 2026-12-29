#include "walk.h"
#include "joint_graph.h"

#include "meios/urdf/urdf_detail.h"

#include "meios/records/frame.h"

#include "meios/diagnostic/diagnostic_code.h"

#include <pugixml.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <numeric>
#include <optional>

namespace meios::detail
{

sdf_joint_graph::sdf_joint_graph(const sdf_frame_graph &frames)
        : m_frames(frames)
        , m_joined(frames.nodes().size())
        , m_parent(frames.nodes().size())
{
    std::iota(m_joined.begin(), m_joined.end(), std::size_t{0});
}

bool sdf_joint_graph::resolve(const sdf_input &in)
{
    const std::vector<sdf_frame_node> &nodes = m_frames.nodes();
    bool ok                                  = true;
    for(std::size_t at = 0; at < nodes.size(); ++at)
        if(nodes[at].kind == frame_kind::joint)
            ok = join(at, in) && ok;
    return ok;
}

std::optional<std::size_t> sdf_joint_graph::parent_joint(std::size_t link) const
{
    return m_parent[link];
}

std::size_t sdf_joint_graph::frame_of(std::size_t link) const
{
    return m_parent[link].value_or(link);
}

// Halves the path as it goes, so that a chain of any length stays cheap to follow.
std::size_t sdf_joint_graph::set_of(std::size_t link)
{
    while(m_joined[link] != link)
    {
        m_joined[link] = m_joined[m_joined[link]];
        link           = m_joined[link];
    }
    return link;
}

// A refused joint joins nothing, so that no later one is refused because of it.
bool sdf_joint_graph::join(std::size_t joint, const sdf_input &in)
{
    const pugi::xml_node element = m_frames.nodes()[joint].element;
    const std::size_t parent     = m_frames.body(sdf_joint_end(m_frames, element, "parent"));
    const std::size_t child      = m_frames.body(sdf_joint_end(m_frames, element, "child"));
    const auto named             = [this](std::size_t at) { return sdf_named(m_frames.nodes()[at].element); };
    const auto refuse            = [&](diagnostic_code code, const std::string &fault)
    {
        bool ok = true;
        report_structural(in.ctx, in.at(element), code, named(joint) + ' ' + fault, ok);
        return ok;
    };
    if(parent == child)
        return refuse(diagnostic_code::unsupported_construct, "has both ends on " + named(child) + ", and joins nothing");
    if(set_of(parent) == set_of(child))
        return refuse(diagnostic_code::unsupported_construct, "closes a loop at " + named(child) + ", and only joints that form no loop are read");
    if(m_parent[child])
        return refuse(diagnostic_code::multiple_parents, "holds " + named(child) + ", which " + named(*m_parent[child]) + " holds already");
    m_joined[set_of(child)] = set_of(parent);
    m_parent[child]         = joint;
    return true;
}

}
