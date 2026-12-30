#include "tree.h"
#include "label_escape.h"

#include "meios/records/link.h"
#include "meios/records/joint.h"

#include <string>
#include <vector>
#include <cstddef>
#include <sstream>
#include <ostream>
#include <string_view>
#include <unordered_set>

namespace meios::cli
{

namespace
{

struct drawing
{
    std::ostream &out;
    const model<double> &robot;
    const child_map &children;
    const child_map &closing;
};

void draw_joint(const drawing &on, const tree_edge &edge, const std::string &prefix, bool last)
{
    const joint<double> &drawn = on.robot.joints[edge.joint];
    on.out << prefix << (last ? "└─ " : "├─ ")
           << '[' << escape_ascii(drawn.name) << ": " << joint_kind_label(drawn.kind) << "] "
           << escape_ascii(on.robot.links[edge.child].name);
}

void draw_below(const drawing &on, std::size_t link, const std::string &prefix)
{
    const std::vector<tree_edge> &edges   = on.children[link];
    const std::vector<tree_edge> &closing = on.closing[link];
    for(std::size_t i = 0; i < edges.size(); ++i)
    {
        const bool last = closing.empty() && i + 1 == edges.size();
        draw_joint(on, edges[i], prefix, last);
        on.out << '\n';
        draw_below(on, edges[i].child, prefix + (last ? "   " : "│  "));
    }
    for(std::size_t i = 0; i < closing.size(); ++i)
    {
        draw_joint(on, closing[i], prefix, i + 1 == closing.size());
        on.out << closing_mark << '\n';
    }
}

}

std::string render_ascii(const model<double> &robot, const child_map &children,
                         const std::vector<std::size_t> &roots)
{
    const std::unordered_set<std::string_view> floating = floating_links(robot);
    const child_map closing                             = build_closing(robot);
    std::ostringstream out;
    const drawing on{out, robot, children, closing};
    if(roots.size() > 1)
        out << "# " << roots.size() << " roots\n";
    for(const std::size_t root : roots)
    {
        const std::string &name = robot.links[root].name;
        out << escape_ascii(name) << (floating.contains(name) ? floating_mark : "") << '\n';
        draw_below(on, root, "");
    }
    return out.str();
}

}
