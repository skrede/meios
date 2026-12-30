#include "loop_mark.h"
#include "joint_graph.h"

#include "meios/records/frame.h"

#include <pugixml.hpp>

#include <vector>
#include <cstddef>
#include <numeric>
#include <optional>

namespace meios::detail
{

sdf_link_sets::sdf_link_sets(std::size_t count)
        : m_next(count)
{
    std::iota(m_next.begin(), m_next.end(), std::size_t{0});
}

bool sdf_link_sets::joined(std::size_t one, std::size_t other)
{
    return last_of(one) == last_of(other);
}

bool sdf_link_sets::join(std::size_t above, std::size_t below)
{
    const std::size_t to   = last_of(above);
    const std::size_t from = last_of(below);
    m_next[from]           = to;
    return from != to;
}

// Halves the path as it goes, so that a chain of any length stays cheap to follow.
std::size_t sdf_link_sets::last_of(std::size_t link)
{
    while(m_next[link] != link)
    {
        m_next[link] = m_next[m_next[link]];
        link         = m_next[link];
    }
    return link;
}

sdf_joint_graph::sdf_joint_graph(const sdf_frame_graph &frames)
        : m_held(frames.world() + 1)
        , m_closing(frames.world() + 1, false)
        , m_frames(frames)
        , m_parent(frames.world() + 1)
{
}

bool sdf_joint_graph::resolve(const sdf_input &in)
{
    const std::vector<sdf_joint_ends> joints = all_ends();
    std::vector<sdf_joint_ends> marked;
    std::vector<sdf_joint_ends> unmarked;
    for(const sdf_joint_ends &one : joints)
        if(one.parent != one.child)
            (sdf_closes_first(element(one.joint)) ? marked : unmarked).push_back(one);
    judge(unmarked);
    judge(marked);
    return check(joints, in);
}

std::optional<std::size_t> sdf_joint_graph::parent_joint(std::size_t link) const
{
    return m_parent[link];
}

bool sdf_joint_graph::closes_loop(std::size_t joint) const
{
    return m_closing[joint];
}

std::size_t sdf_joint_graph::frame_of(std::size_t link) const
{
    return m_parent[link].value_or(link);
}

std::vector<sdf_joint_ends> sdf_joint_graph::all_ends() const
{
    const std::vector<sdf_frame_node> &nodes = m_frames.nodes();
    const auto linked                        = [&](std::size_t joint, const char *end) { return m_frames.body(sdf_joint_end(m_frames, nodes[joint].element, end)); };
    std::vector<sdf_joint_ends> out;
    for(std::size_t at = 0; at < nodes.size(); ++at)
        if(nodes[at].kind == frame_kind::joint)
            out.push_back({at, linked(at, "parent"), linked(at, "child")});
    return out;
}

// The joints that hold nothing yet wait until all of these were judged, since a later one may join their links.
void sdf_joint_graph::judge(const std::vector<sdf_joint_ends> &joints)
{
    std::vector<sdf_joint_ends> aside;
    for(const sdf_joint_ends &one : joints)
        if(!hold(one))
            aside.push_back(one);
    for(const sdf_joint_ends &one : aside)
        m_closing[one.joint] = m_held.joined(one.parent, one.child);
}

// Never lets a joint hold a link in the tree it leads from, so the joints that hold links form no ring.
bool sdf_joint_graph::hold(const sdf_joint_ends &one)
{
    if(m_parent[one.child] || !m_held.join(one.parent, one.child))
        return false;
    m_parent[one.child] = one.joint;
    return true;
}

bool sdf_joint_graph::left_over(const sdf_joint_ends &one) const
{
    return one.parent != one.child && !m_closing[one.joint] && m_parent[one.child] != one.joint;
}

pugi::xml_node sdf_joint_graph::element(std::size_t at) const
{
    return m_frames.nodes()[at].element;
}

}
