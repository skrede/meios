#include "walk.h"
#include "loop_mark.h"
#include "joint_graph.h"
#include "joint_rings.h"

#include "meios/urdf/urdf_detail.h"

#include "meios/records/frame.h"

#include "meios/diagnostic/diagnostic_code.h"

#include <pugixml.hpp>

#include <ranges>
#include <string>
#include <vector>
#include <cstddef>
#include <algorithm>

namespace meios::detail
{

namespace
{

constexpr const char *mark = "<must_be_loop_joint>";

}

void sdf_joint_graph::warn_idle_marks(const sdf_input &in) const
{
    for(std::size_t at = 0; at < m_frames.nodes().size(); ++at)
        if(m_frames.nodes()[at].kind == frame_kind::joint && !m_closing[at] && sdf_closes_first(element(at)))
            warn_sdf_loop_mark(element(at), in);
}

// A joint left over whose links a marked joint joins is no fault of its own, unless it enters a ring: the mark is at fault then.
bool sdf_joint_graph::check(const std::vector<sdf_joint_ends> &joints, const sdf_input &in)
{
    bool ok = std::ranges::none_of(joints, [this](const sdf_joint_ends &one) { return left_over(one); });
    const std::vector<bool> none(m_closing.size(), false);
    const std::vector<bool> on_ring  = ok ? none : sdf_joints_on_rings(m_closing.size(), joints);
    const std::vector<bool> at_fault = ok ? none : marks_at_fault(joints);
    for(const sdf_joint_ends &one : joints)
        if(one.parent == one.child)
            report_structural(in.ctx, in.at(element(one.joint)), diagnostic_code::unsupported_construct,
                              named(one.joint) + " has both ends on " + named(one.child) + ", and joins nothing", ok);
        else if(left_over(one) && (on_ring[m_parent[one.child].value()] || !m_held.joined(one.parent, one.child)))
            refuse_second_parent(one, on_ring[m_parent[one.child].value()], in);
        else if(at_fault[one.joint])
            refuse_sdf_loop_mark(element(one.joint), in);
    return ok;
}

// Says how to cut a ring where the joint enters it, and does not promise that the document is whole then.
void sdf_joint_graph::refuse_second_parent(const sdf_joint_ends &one, bool holder_on_ring, const sdf_input &in) const
{
    const std::string late   = named(one.joint);
    const std::string held   = named(one.child);
    const std::string holder = named(m_parent[one.child].value());
    std::string fault        = late + " holds " + held + ", which " + holder + " holds already, and closes no loop that could be cut there";
    if(holder_on_ring)
        fault += "; to cut the ring of joints through " + held + " at " + holder + " instead, " +
                (sdf_closes_first(element(one.joint)) ? "mark " + holder + " with " + mark + ", and not " + late
                                                      : "write " + late + " before " + holder + ", or mark " + holder + " with " + mark);
    bool unused = true;
    report_structural(in.ctx, in.at(element(one.joint)), diagnostic_code::multiple_parents, fault, unused);
}

std::vector<bool> sdf_joint_graph::marks_at_fault(const std::vector<sdf_joint_ends> &joints) const
{
    std::vector<bool> out(m_closing.size(), false);
    sdf_link_sets all(m_closing.size());
    for(const sdf_joint_ends &one : joints)
        if(!sdf_closes_first(element(one.joint)))
            all.join(one.parent, one.child);
    for(const sdf_joint_ends &one : joints | std::views::reverse)
        if(m_parent[one.child] == one.joint && sdf_closes_first(element(one.joint)))
            out[one.joint] = !all.join(one.parent, one.child);
    return out;
}

std::string sdf_joint_graph::named(std::size_t at) const
{
    return sdf_named(element(at));
}

}
