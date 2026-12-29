#ifndef HPP_GUARD_MEIOS_SDF_JOINT_GRAPH_H
#define HPP_GUARD_MEIOS_SDF_JOINT_GRAPH_H

#include "sdf_detail.h"
#include "frame_graph.h"

#include <vector>
#include <cstddef>
#include <optional>

namespace meios::detail
{

// What the joints of a model hold together: a tree for each link that is no joint's child, and one for the world. Links,
// joints and the world go by their places in the frame graph, which has to be resolved and to outlive this.
class sdf_joint_graph
{
public:
    explicit sdf_joint_graph(const sdf_frame_graph &frames);

    // Refuses each joint that closes a loop with those before it, or whose child has a parent already. False after a refusal.
    // The functions below answer only once this was true.
    bool resolve(const sdf_input &in);

    std::optional<std::size_t> parent_joint(std::size_t link) const;

    // The frame that everything a link holds is expressed in: that of its parent joint, or its own without one.
    std::size_t frame_of(std::size_t link) const;

private:
    const sdf_frame_graph &m_frames;
    // The forest of a union-find: each link leads to another one of its set, and the last one to itself.
    std::vector<std::size_t> m_joined;
    std::vector<std::optional<std::size_t>> m_parent;

    std::size_t set_of(std::size_t link);

    bool join(std::size_t joint, const sdf_input &in);
};

}

#endif
