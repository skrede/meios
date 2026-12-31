#include "walk.h"
#include "loop_mark.h"
#include "joint_graph.h"

#include "meios/urdf/urdf_detail.h"

#include "meios/records/frame.h"

#include "meios/diagnostic/diagnostic_code.h"

#include <pugixml.hpp>

#include <string>
#include <vector>
#include <cstddef>

namespace meios::detail
{

void sdf_joint_graph::warn_idle_marks(const sdf_input &in) const
{
    for(std::size_t at = 0; at < m_frames.nodes().size(); ++at)
        if(m_frames.nodes()[at].kind == frame_kind::joint && !m_closing[at] && sdf_closes_first(element(at)))
            warn_sdf_loop_mark(element(at), in);
}

// Where a set of links has no cut, at least one joint is left over whose ends nothing joins. One whose ends the marked joints join
// is at no fault of its own.
bool sdf_joint_graph::check(const std::vector<sdf_joint_ends> &joints, const sdf_input &in)
{
    bool ok = true;
    for(const sdf_joint_ends &one : joints)
        if(one.parent == one.child)
            report_structural(in.ctx, in.at(element(one.joint)), diagnostic_code::unsupported_construct,
                              named(one.joint) + " has both ends on " + named(one.child) + ", and joins nothing", ok);
        else if(left_over(one))
        {
            ok = false;
            if(!m_held.joined(one.parent, one.child))
                refuse_second_parent(one, in);
        }
    return ok;
}

void sdf_joint_graph::refuse_second_parent(const sdf_joint_ends &one, const sdf_input &in) const
{
    bool unused = true;
    report_structural(in.ctx, in.at(element(one.joint)), diagnostic_code::multiple_parents,
                      named(one.joint) + " holds " + named(one.child) + ", which " + named(m_parent[one.child].value()) +
                              " holds already, and closes no loop that could be cut there",
                      unused);
}

std::string sdf_joint_graph::named(std::size_t at) const
{
    return sdf_named(element(at));
}

}
