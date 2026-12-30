#ifndef HPP_GUARD_MEIOS_SDF_JOINT_GRAPH_H
#define HPP_GUARD_MEIOS_SDF_JOINT_GRAPH_H

#include "sdf_detail.h"
#include "frame_graph.h"

#include <pugixml.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <optional>

namespace meios::detail
{

// The two links a joint leads between.
struct sdf_joint_ends
{
    std::size_t joint;
    std::size_t parent;
    std::size_t child;
};

// A union-find over the links and the world.
class sdf_link_sets
{
public:
    explicit sdf_link_sets(std::size_t count);

    bool joined(std::size_t one, std::size_t other);

    // False if the two were in one set already.
    bool join(std::size_t above, std::size_t below);

private:
    // Each link leads to another one of its set, and the last one to itself.
    std::vector<std::size_t> m_next;

    std::size_t last_of(std::size_t link);
};

// What the joints of a model hold together: a tree for each link that no joint holds, and one for the world. Links,
// joints and the world go by their places in the frame graph, which has to be resolved and to outlive this.
class sdf_joint_graph
{
public:
    explicit sdf_joint_graph(const sdf_frame_graph &frames);

    // Decides which joint holds a link and which closes a loop. The first joint that leads to a link holds it, unless the joints
    // that hold a link join its two ends without it. Every other one closes a loop if those joints, later ones included, join its
    // ends, and is refused if they do not. The marked joints are judged after all others, so that each closes a loop if it can.
    // False after a refusal. The functions below answer only once this was true.
    bool resolve(const sdf_input &in);

    // Apart from resolve, since a later stage may refuse the document, and that needs no word on its marks.
    void warn_idle_marks(const sdf_input &in) const;

    // The joint that holds the link, never one that closes a loop.
    std::optional<std::size_t> parent_joint(std::size_t link) const;

    bool closes_loop(std::size_t joint) const;

    // The frame that everything a link holds is expressed in: that of its parent joint, or its own without one.
    std::size_t frame_of(std::size_t link) const;

private:
    sdf_link_sets m_held;
    std::vector<bool> m_closing;
    const sdf_frame_graph &m_frames;
    std::vector<std::optional<std::size_t>> m_parent;

    std::vector<sdf_joint_ends> all_ends() const;

    void judge(const std::vector<sdf_joint_ends> &joints);

    bool hold(const sdf_joint_ends &one);

    bool left_over(const sdf_joint_ends &one) const;

    // False if a joint is left over or has both ends on one link, after a report of what is at fault.
    bool check(const std::vector<sdf_joint_ends> &joints, const sdf_input &in);

    void refuse_second_parent(const sdf_joint_ends &one, bool holder_on_ring, const sdf_input &in) const;

    // The marked joints that hold a link though the ends of the unmarked joints, and of the marked ones further down, join their
    // two links. If a marked joint joins the links of a joint left over, there is one.
    std::vector<bool> marks_at_fault(const std::vector<sdf_joint_ends> &joints) const;

    pugi::xml_node element(std::size_t at) const;

    std::string named(std::size_t at) const;
};

}

#endif
