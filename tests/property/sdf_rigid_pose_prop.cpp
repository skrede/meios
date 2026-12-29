#include "../unit/rotation_matrix.h"

#include "meios/sdf/rigid_pose.h"

#include <rapidcheck.h>
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <cstdint>
#include <numbers>

using namespace meios::detail;

namespace
{

// Drawn at the full size, since a range starts out narrow in the first runs otherwise.
double drawn(double low, double high)
{
    constexpr std::int64_t steps = 1'000'000'000'000;
    return low + (high - low) * static_cast<double>(*rc::gen::resize(rc::kNominalSize, rc::gen::inRange<std::int64_t>(0, steps + 1))) / static_cast<double>(steps);
}

double drawn_pitch()
{
    const double lock = *rc::gen::element(-1.0, 1.0) * std::numbers::pi / 2.0;
    switch(*rc::gen::element(0, 1, 2, 3))
    {
        case 0:
            return lock + drawn(-1e-9, 1e-9);
        case 1:
            return lock + drawn(-2e-14, 2e-14);
        default:
            return drawn(-std::numbers::pi, std::numbers::pi);
    }
}

rigid_pose drawn_pose()
{
    const meios::vector3<double> shift{drawn(-10.0, 10.0), drawn(-10.0, 10.0), drawn(-10.0, 10.0)};
    const meios::rpy<double> angles{drawn(-std::numbers::pi, std::numbers::pi), drawn_pitch(), drawn(-std::numbers::pi, std::numbers::pi)};
    return sdf_rigid({{}, shift, angles, false, {}});
}

double length(const meios::vector3<double> &v)
{
    return std::hypot(v.x, v.y, v.z);
}

meios::vector3<double> along(const matrix &turn, const meios::vector3<double> &v)
{
    return {turn[0][0] * v.x + turn[0][1] * v.y + turn[0][2] * v.z, turn[1][0] * v.x + turn[1][1] * v.y + turn[1][2] * v.z, turn[2][0] * v.x + turn[2][1] * v.y + turn[2][2] * v.z};
}

}

TEST_CASE("the angles of a pose turn as the pose does", "[sdf][property]")
{
    REQUIRE(rc::check("a matrix taken apart and composed again is the matrix",
                      []
                      {
                          const rigid_pose one = drawn_pose();
                          RC_ASSERT(angle_between(one.turn, turned_by(sdf_transform(one).rotation)) < 1e-13);
                      }));
}

TEST_CASE("a pose and its inverse compose to the identity", "[sdf][property]")
{
    REQUIRE(rc::check("in either order, by the library and by the product written out",
                      []
                      {
                          const matrix still{{{1.0, 0.0, 0.0}, {0.0, 1.0, 0.0}, {0.0, 0.0, 1.0}}};
                          const rigid_pose one  = drawn_pose();
                          const rigid_pose back = sdf_inverse(one);
                          for(const rigid_pose &whole : {sdf_composed(one, back), sdf_composed(back, one)})
                          {
                              RC_ASSERT(angle_between(whole.turn, still) < 1e-13);
                              RC_ASSERT(length(whole.shift) < 1e-13);
                          }
                          RC_ASSERT(angle_between(product(one.turn, back.turn), still) < 1e-13);
                          const meios::vector3<double> there = along(one.turn, back.shift);
                          RC_ASSERT(length({there.x + one.shift.x, there.y + one.shift.y, there.z + one.shift.z}) < 1e-13);
                      }));
}
