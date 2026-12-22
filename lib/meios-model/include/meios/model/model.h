#ifndef HPP_GUARD_MEIOS_MODEL_MODEL_MODEL_H
#define HPP_GUARD_MEIOS_MODEL_MODEL_MODEL_H

#include "meios/model/structure.h"
#include "meios/model/topology.h"

#include "meios/records/link.h"
#include "meios/records/frame.h"
#include "meios/records/joint.h"
#include "meios/records/material.h"
#include "meios/records/extension.h"
#include "meios/records/floating_root.h"
#include "meios/records/loop_constraint.h"

#include "meios/math/rotations.h"

#include <string>
#include <vector>
#include <variant>
#include <optional>
#include <unordered_map>

namespace meios
{

template <typename Scalar = double>
struct model
{
    std::string name;
    std::optional<std::string> version;
    structure kind;
    std::variant<rpy<Scalar>, quaternion<Scalar>, axis_angle<Scalar>> rotation;
    std::vector<link<Scalar>> links;
    std::vector<joint<Scalar>> joints;
    std::vector<material<Scalar>> materials;
    std::vector<loop_constraint<Scalar>> loops;
    std::unordered_map<std::string, int> link_index;
    std::unordered_map<std::string, int> joint_index;
    robot_topology topo;
    std::vector<extension> extensions;
    std::vector<frame<Scalar>> frames;
    std::vector<floating_root<Scalar>> floating_roots;
};

}

#endif
