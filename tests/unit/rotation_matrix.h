#ifndef HPP_GUARD_MEIOS_UNIT_ROTATION_MATRIX_H
#define HPP_GUARD_MEIOS_UNIT_ROTATION_MATRIX_H

#include <meios/math/rotations.h>

#include <array>
#include <cmath>
#include <cstddef>

namespace
{

using matrix = std::array<std::array<double, 3>, 3>;

inline matrix product(const matrix &a, const matrix &b)
{
    matrix out{};
    for(std::size_t row = 0; row < 3; ++row)
        for(std::size_t col = 0; col < 3; ++col)
            for(std::size_t k = 0; k < 3; ++k)
                out[row][col] += a[row][k] * b[k][col];
    return out;
}

inline matrix about_x(double angle)
{
    const double c = std::cos(angle);
    const double s = std::sin(angle);
    return {{{1.0, 0.0, 0.0}, {0.0, c, -s}, {0.0, s, c}}};
}

inline matrix about_y(double angle)
{
    const double c = std::cos(angle);
    const double s = std::sin(angle);
    return {{{c, 0.0, s}, {0.0, 1.0, 0.0}, {-s, 0.0, c}}};
}

inline matrix about_z(double angle)
{
    const double c = std::cos(angle);
    const double s = std::sin(angle);
    return {{{c, -s, 0.0}, {s, c, 0.0}, {0.0, 0.0, 1.0}}};
}

inline matrix turned_by(const meios::rpy<double> &angles)
{
    return product(about_z(angles.yaw), product(about_y(angles.pitch), about_x(angles.roll)));
}

// The angle of the rotation from a to b. The sine comes from the antisymmetric part, since the arc cosine of the trace
// loses half the digits near zero.
inline double angle_between(const matrix &a, const matrix &b)
{
    matrix d{};
    for(std::size_t row = 0; row < 3; ++row)
        for(std::size_t col = 0; col < 3; ++col)
            for(std::size_t k = 0; k < 3; ++k)
                d[row][col] += a[k][row] * b[k][col];
    const double sine = 0.5 * std::hypot(d[2][1] - d[1][2], d[0][2] - d[2][0], d[1][0] - d[0][1]);
    return std::atan2(sine, 0.5 * (d[0][0] + d[1][1] + d[2][2] - 1.0));
}

}

#endif
