#include "tree.h"
#include "joint_dof.h"
#include "label_escape.h"

#include "meios/records/link.h"
#include "meios/records/joint.h"

#include <string>
#include <sstream>
#include <ostream>
#include <string_view>
#include <unordered_set>

namespace meios::cli
{

namespace
{

bool is_movable(joint_kind kind)
{
    return motion_dimension(kind) > 0;
}

void write_node(std::ostream &out, const std::string &name, bool floating)
{
    const std::string shown = escape_dot(name);
    out << "  \"" << shown << '"';
    if(floating)
        out << " [label=\"" << shown << floating_mark << "\"]";
    out << ";\n";
}

void write_edge(std::ostream &out, const joint<double> &edge)
{
    const std::string_view style = edge.closes_loop ? "dotted" : (is_movable(edge.kind) ? "solid" : "dashed");
    out << "  \"" << escape_dot(edge.parent) << "\" -> \"" << escape_dot(edge.child)
        << "\" [label=\"" << escape_dot(edge.name) << ": " << joint_kind_label(edge.kind)
        << "\", style=" << style << (edge.closes_loop ? ", color=red" : "") << "];\n";
}

}

std::string render_dot(const model<double> &robot)
{
    const std::unordered_set<std::string_view> floating = floating_links(robot);
    std::ostringstream out;
    out << "digraph robot {\n";
    for(const link<double> &node : robot.links)
        write_node(out, node.name, floating.contains(node.name));
    for(const joint<double> &edge : robot.joints)
        write_edge(out, edge);
    out << "}\n";
    return out.str();
}

}
