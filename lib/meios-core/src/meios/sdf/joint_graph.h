#ifndef HPP_GUARD_MEIOS_SDF_JOINT_GRAPH_H
#define HPP_GUARD_MEIOS_SDF_JOINT_GRAPH_H

#include "sdf_detail.h"
#include "frame_graph.h"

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

// What the joints of a model hold together: a tree for each link that no joint holds, and one for the world. Links,
// joints and the world go by their places in the frame graph, which has to be resolved and to outlive this.
class sdf_joint_graph
{
public:
    explicit sdf_joint_graph(const sdf_frame_graph &frames);

    // Decides which joint holds a link and which closes a loop. The first joint that leads to a link holds it, unless the joints
    // that hold a link join its two ends without it. Every other one closes a loop if those joints, later ones included, join its
    // ends, and is refused if they do not. False after a refusal. The functions below answer only once this was true.
    bool resolve(const sdf_input &in);

    // The joint that holds the link, never one that closes a loop.
    std::optional<std::size_t> parent_joint(std::size_t link) const;

    bool closes_loop(std::size_t joint) const;

    // The frame that everything a link holds is expressed in: that of its parent joint, or its own without one.
    std::size_t frame_of(std::size_t link) const;

private:
    std::vector<bool> m_closing;
    const sdf_frame_graph &m_frames;
    // The forest of a union-find: each link leads to another one of its set, and the last one to itself.
    std::vector<std::size_t> m_joined;
    std::vector<std::optional<std::size_t>> m_parent;

    std::vector<sdf_joint_ends> all_ends() const;

    std::size_t set_of(std::size_t link);

    bool hold(const sdf_joint_ends &one);

    // False if a joint holds nothing and closes no loop, after a report of each one.
    bool check(const std::vector<sdf_joint_ends> &joints, const sdf_input &in) const;

    void refuse_second_parent(const sdf_joint_ends &one, const std::vector<bool> &on_ring, const sdf_input &in) const;

    std::string named(std::size_t at) const;
};

}

#endif
