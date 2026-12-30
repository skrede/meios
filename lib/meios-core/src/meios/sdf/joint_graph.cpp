#include "walk.h"
#include "joint_graph.h"
#include "joint_rings.h"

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
        : m_closing(frames.world() + 1, false)
        , m_frames(frames)
        , m_joined(frames.world() + 1)
        , m_parent(frames.world() + 1)
{
    std::iota(m_joined.begin(), m_joined.end(), std::size_t{0});
}

bool sdf_joint_graph::resolve(const sdf_input &in)
{
    const std::vector<sdf_joint_ends> joints = all_ends();
    std::vector<sdf_joint_ends> aside;
    for(const sdf_joint_ends &one : joints)
        if(one.parent != one.child && !hold(one))
            aside.push_back(one);
    for(const sdf_joint_ends &one : aside)
        m_closing[one.joint] = set_of(one.parent) == set_of(one.child);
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

// Never lets a joint hold a link in the tree it leads from, so the joints that hold links form no ring.
bool sdf_joint_graph::hold(const sdf_joint_ends &one)
{
    const std::size_t above = set_of(one.parent);
    const std::size_t below = set_of(one.child);
    if(above == below || m_parent[one.child])
        return false;
    m_joined[below]     = above;
    m_parent[one.child] = one.joint;
    return true;
}

bool sdf_joint_graph::check(const std::vector<sdf_joint_ends> &joints, const sdf_input &in) const
{
    std::optional<std::vector<bool>> on_ring;
    bool ok = true;
    for(const sdf_joint_ends &one : joints)
        if(one.parent == one.child)
            report_structural(in.ctx, in.at(m_frames.nodes()[one.joint].element), diagnostic_code::unsupported_construct,
                              named(one.joint) + " has both ends on " + named(one.child) + ", and joins nothing", ok);
        else if(m_parent[one.child] != one.joint && !m_closing[one.joint])
        {
            if(!on_ring)
                on_ring = sdf_joints_on_rings(m_joined.size(), joints);
            refuse_second_parent(one, *on_ring, in);
            ok = false;
        }
    return ok;
}

// Says how to cut a ring where the joint enters it, and does not promise that the document is whole then.
void sdf_joint_graph::refuse_second_parent(const sdf_joint_ends &one, const std::vector<bool> &on_ring, const sdf_input &in) const
{
    const std::size_t holder = m_parent[one.child].value();
    std::string fault        = named(one.joint) + " holds " + named(one.child) + ", which " + named(holder) + " holds already, and closes no loop that could be cut there";
    if(on_ring[holder])
        fault += "; to cut the ring of joints through " + named(one.child) + " at " + named(holder) + " instead, write " + named(one.joint) + " before " + named(holder);
    bool unused = true;
    report_structural(in.ctx, in.at(m_frames.nodes()[one.joint].element), diagnostic_code::multiple_parents, fault, unused);
}

std::string sdf_joint_graph::named(std::size_t at) const
{
    return sdf_named(m_frames.nodes()[at].element);
}

}
