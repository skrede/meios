#include "loop_mark.h"
#include "joint_graph.h"
#include "joint_recut.h"

#include "meios/records/frame.h"

#include <pugixml.hpp>

#include <vector>
#include <cstddef>
#include <optional>
#include <algorithm>

namespace meios::detail
{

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
    if(std::ranges::any_of(joints, [this](const sdf_joint_ends &one) { return left_over(one); }))
        recut(unmarked, marked);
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

// Changes nothing in a set of links that has no joint left over, so that a fault elsewhere in the document moves no cut.
void sdf_joint_graph::recut(const std::vector<sdf_joint_ends> &unmarked, const std::vector<sdf_joint_ends> &marked)
{
    sdf_joint_recut fresh(m_parent.size(), unmarked, marked);
    std::vector<bool> amiss(m_parent.size(), false);
    for(const std::vector<sdf_joint_ends> *part : {&unmarked, &marked})
        for(const sdf_joint_ends &one : *part)
            if(left_over(one))
                amiss[fresh.set_of(one.child)] = fresh.possible(one.child);
    for(std::size_t link = 0; link < m_parent.size(); ++link)
        if(amiss[fresh.set_of(link)])
            m_parent[link] = fresh.holder(link);
    for(const std::vector<sdf_joint_ends> *part : {&unmarked, &marked})
        for(const sdf_joint_ends &one : *part)
            if(amiss[fresh.set_of(one.child)])
                m_closing[one.joint] = m_parent[one.child] != one.joint;
}

pugi::xml_node sdf_joint_graph::element(std::size_t at) const
{
    return m_frames.nodes()[at].element;
}

}
