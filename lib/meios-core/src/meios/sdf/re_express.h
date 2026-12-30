#ifndef HPP_GUARD_MEIOS_SDF_RE_EXPRESS_H
#define HPP_GUARD_MEIOS_SDF_RE_EXPRESS_H

#include "sdf_detail.h"
#include "frame_graph.h"
#include "joint_graph.h"

#include "meios/records/link.h"
#include "meios/records/frame.h"
#include "meios/records/joint.h"
#include "meios/records/authored_pose.h"
#include "meios/records/floating_root.h"

#include "meios/math/transform.h"

#include <vector>
#include <cstddef>
#include <optional>

namespace meios::detail
{

// The pose that is written in the frame base, or base itself without one, in the coordinates of the frame reference.
transform<double> sdf_expressed(const sdf_frame_graph &graph, std::size_t base, const std::optional<authored_pose<double>> &written, std::size_t reference);

// One for each frame of a resolved graph, in its order. Empty after a refusal.
std::optional<std::vector<frame<double>>> sdf_frame_records(const sdf_frame_graph &graph, const sdf_joint_graph &tree, const sdf_input &in);

// One for each link that no joint holds, in document order, at its place in the world. Empty after a refusal.
std::optional<std::vector<floating_root<double>>> sdf_floating_roots(const sdf_frame_graph &graph, const sdf_joint_graph &tree, const sdf_input &in);

// Places the joints in the frames of the links they hang on, turns their axes into their own frames, and names both
// links. False after a refusal.
bool place_sdf_joints(const sdf_frame_graph &graph, const sdf_joint_graph &tree, std::vector<joint<double>> &joints, const sdf_input &in);

// Places what the links hold, which stand in the order of their nodes. False after a refusal.
bool place_sdf_parts(const sdf_frame_graph &graph, const sdf_joint_graph &tree, const std::vector<sdf_link_nodes> &nodes, std::vector<link<double>> &links, const sdf_input &in);

}

#endif
