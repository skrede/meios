#ifndef HPP_GUARD_MEIOS_SDF_RIGID_POSE_H
#define HPP_GUARD_MEIOS_SDF_RIGID_POSE_H

#include "meios/records/authored_pose.h"

#include "meios/math/vector3.h"
#include "meios/math/transform.h"

#include <array>

namespace meios::detail
{

// Indexed by row, then by column.
using rotation_matrix = std::array<std::array<double, 3>, 3>;

struct rigid_pose
{
    rotation_matrix turn;
    vector3<double> shift;
};

rigid_pose sdf_identity_pose();

// The pose of inner, which is given in the frame outer is the pose of, in the frame outer is given in.
rigid_pose sdf_composed(const rigid_pose &outer, const rigid_pose &inner);

rigid_pose sdf_inverse(const rigid_pose &one);

vector3<double> sdf_turned(const rotation_matrix &turn, const vector3<double> &v);

// For any vector of finite numbers but the zero vector, however long or short.
vector3<double> sdf_unit_vector(const vector3<double> &v);

// A quaternion need not be of unit length, only not zero.
rigid_pose sdf_rigid(const authored_pose<double> &written);

transform<double> sdf_transform(const rigid_pose &one);

// For a pose nothing is composed with: the angles pass on as the document writes them, in radians.
transform<double> sdf_as_written(const authored_pose<double> &written);

bool sdf_finite(const transform<double> &one);

}

#endif
