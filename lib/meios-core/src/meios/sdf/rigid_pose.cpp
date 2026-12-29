#include "rigid_pose.h"

#include "meios/math/rotations.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <variant>
#include <algorithm>

namespace meios::detail
{

namespace
{

constexpr double radians_per_degree = std::numbers::pi / 180.0;

// Lies above the rounding of a composed quarter turn, about 1e-16. Dropping a yaw below it turns the result by up to twice
// as much.
constexpr double level_threshold = 1e-14;

vector3<double> sum(const vector3<double> &a, const vector3<double> &b)
{
    return {a.x + b.x, a.y + b.y, a.z + b.z};
}

rpy<double> in_radians(const rpy<double> &angles, bool degrees)
{
    const double unit = degrees ? radians_per_degree : 1.0;
    return {angles.roll * unit, angles.pitch * unit, angles.yaw * unit};
}

// Rz(yaw) * Ry(pitch) * Rx(roll).
rotation_matrix matrix_of(const rpy<double> &angles)
{
    const double sr = std::sin(angles.roll);
    const double cr = std::cos(angles.roll);
    const double sp = std::sin(angles.pitch);
    const double cp = std::cos(angles.pitch);
    const double sy = std::sin(angles.yaw);
    const double cy = std::cos(angles.yaw);
    return {{{cy * cp, cy * sp * sr - sy * cr, cy * sp * cr + sy * sr}, {sy * cp, sy * sp * sr + cy * cr, sy * sp * cr - cy * sr}, {-sp, cp * sr, cp * cr}}};
}

// The largest component is divided out first, so that the norm of a huge or tiny quaternion neither overflows nor vanishes.
quaternion<double> of_unit_length(const quaternion<double> &q)
{
    const double largest = std::max({std::abs(q.w), std::abs(q.x), std::abs(q.y), std::abs(q.z)});
    const quaternion<double> scaled{q.w / largest, q.x / largest, q.y / largest, q.z / largest};
    const double norm = std::sqrt(scaled.w * scaled.w + scaled.x * scaled.x + scaled.y * scaled.y + scaled.z * scaled.z);
    return {scaled.w / norm, scaled.x / norm, scaled.y / norm, scaled.z / norm};
}

rotation_matrix matrix_of(const quaternion<double> &written)
{
    const auto [w, x, y, z] = of_unit_length(written);
    return {{{1.0 - 2.0 * (y * y + z * z), 2.0 * (x * y - w * z), 2.0 * (x * z + w * y)},
             {2.0 * (x * y + w * z), 1.0 - 2.0 * (x * x + z * z), 2.0 * (y * z - w * x)},
             {2.0 * (x * z - w * y), 2.0 * (y * z + w * x), 1.0 - 2.0 * (x * x + y * y)}}};
}

// Roll is taken from the matrix after yaw is removed from it, so that the two fit together at any pitch. At a pitch of a
// quarter turn only a combination of the two is determined, and yaw is set to zero.
rpy<double> angles_of(const rotation_matrix &m)
{
    const double level = std::hypot(m[0][0], m[1][0]);
    const double yaw   = level < level_threshold ? 0.0 : std::atan2(m[1][0], m[0][0]);
    const double s     = std::sin(yaw);
    const double c     = std::cos(yaw);
    const double roll  = std::atan2(s * m[0][2] - c * m[1][2], c * m[1][1] - s * m[0][1]);
    return {roll, std::atan2(-m[2][0], level), yaw};
}

}

rigid_pose sdf_identity_pose()
{
    return {{{{1.0, 0.0, 0.0}, {0.0, 1.0, 0.0}, {0.0, 0.0, 1.0}}}, {0.0, 0.0, 0.0}};
}

vector3<double> sdf_turned(const rotation_matrix &turn, const vector3<double> &v)
{
    const auto along = [&v](const std::array<double, 3> &row) { return row[0] * v.x + row[1] * v.y + row[2] * v.z; };
    return {along(turn[0]), along(turn[1]), along(turn[2])};
}

vector3<double> sdf_unit_vector(const vector3<double> &v)
{
    const double largest = std::max({std::abs(v.x), std::abs(v.y), std::abs(v.z)});
    const vector3<double> scaled{v.x / largest, v.y / largest, v.z / largest};
    const double norm = std::sqrt(scaled.x * scaled.x + scaled.y * scaled.y + scaled.z * scaled.z);
    return {scaled.x / norm, scaled.y / norm, scaled.z / norm};
}

rigid_pose sdf_composed(const rigid_pose &outer, const rigid_pose &inner)
{
    rigid_pose out{{}, sum(outer.shift, sdf_turned(outer.turn, inner.shift))};
    for(std::size_t row = 0; row < 3; ++row)
        for(std::size_t col = 0; col < 3; ++col)
            for(std::size_t k = 0; k < 3; ++k)
                out.turn[row][col] += outer.turn[row][k] * inner.turn[k][col];
    return out;
}

rigid_pose sdf_inverse(const rigid_pose &one)
{
    rigid_pose out{};
    for(std::size_t row = 0; row < 3; ++row)
        for(std::size_t col = 0; col < 3; ++col)
            out.turn[row][col] = one.turn[col][row];
    out.shift = sdf_turned(out.turn, {-one.shift.x, -one.shift.y, -one.shift.z});
    return out;
}

rigid_pose sdf_rigid(const authored_pose<double> &written)
{
    if(const quaternion<double> *turn = std::get_if<quaternion<double>>(&written.rotation))
        return {matrix_of(*turn), written.translation};
    return {matrix_of(in_radians(std::get<rpy<double>>(written.rotation), written.degrees)), written.translation};
}

transform<double> sdf_transform(const rigid_pose &one)
{
    return {one.shift, angles_of(one.turn)};
}

transform<double> sdf_as_written(const authored_pose<double> &written)
{
    if(const rpy<double> *angles = std::get_if<rpy<double>>(&written.rotation))
        return {written.translation, in_radians(*angles, written.degrees)};
    return sdf_transform(sdf_rigid(written));
}

bool sdf_finite(const transform<double> &one)
{
    const auto &[shift, turn] = one;
    return std::ranges::all_of(std::array{shift.x, shift.y, shift.z, turn.roll, turn.pitch, turn.yaw}, [](double number) { return std::isfinite(number); });
}

}
