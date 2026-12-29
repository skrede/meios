#include "rotation_matrix.h"

#include "meios/sdf/rigid_pose.h"

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cmath>
#include <limits>
#include <random>
#include <string>
#include <vector>
#include <cstdint>
#include <fstream>
#include <numbers>
#include <sstream>
#include <variant>
#include <filesystem>

using namespace meios::detail;

namespace
{

constexpr double quarter = std::numbers::pi / 2.0;

struct worked_row
{
    meios::rpy<double> angles;
    matrix turn;
    meios::quaternion<double> spun;
};

worked_row row_of(const std::string &line)
{
    std::istringstream in(line);
    worked_row out{};
    in >> out.angles.roll >> out.angles.pitch >> out.angles.yaw;
    for(std::array<double, 3> &row : out.turn)
        in >> row[0] >> row[1] >> row[2];
    in >> out.spun.w >> out.spun.x >> out.spun.y >> out.spun.z;
    REQUIRE(in);
    return out;
}

std::vector<worked_row> worked_rows()
{
    std::ifstream in(std::filesystem::path(MEIOS_GOLDEN_DIR) / "urdf" / "rpy_reference.cases");
    std::vector<worked_row> rows;
    for(std::string line; std::getline(in, line);)
        if(!line.empty() && line.front() != '#')
            rows.push_back(row_of(line));
    REQUIRE(rows.size() >= 7);
    return rows;
}

meios::authored_pose<double> written(const std::variant<meios::rpy<double>, meios::quaternion<double>> &rotation, const meios::vector3<double> &shift = {})
{
    return {{}, shift, rotation, false, {}};
}

double error_after_extraction(const rigid_pose &one)
{
    return angle_between(one.turn, turned_by(sdf_transform(one).rotation));
}

void check_near(const meios::vector3<double> &shift, double x, double y, double z)
{
    CHECK(std::hypot(shift.x - x, shift.y - y, shift.z - z) < 1e-14);
}

}

TEST_CASE("angles and quaternions turn as the rotation reference says", "[sdf][rigid]")
{
    for(const worked_row &row : worked_rows())
    {
        CAPTURE(row.angles.roll, row.angles.pitch, row.angles.yaw);
        CHECK(angle_between(sdf_rigid(written(row.angles)).turn, row.turn) < 1e-14);
        CHECK(angle_between(sdf_rigid(written(row.spun)).turn, row.turn) < 1e-14);
        CHECK(angle_between(turned_by(sdf_as_written(written(row.spun)).rotation), row.turn) < 1e-14);
    }
}

TEST_CASE("a pose composes with the shift of the inner one turned, and with its inverse to the identity", "[sdf][rigid]")
{
    const rigid_pose outer    = sdf_rigid(written(meios::rpy<double>{0.0, 0.0, quarter}, {1.0, 2.0, 3.0}));
    const rigid_pose inner    = sdf_rigid(written(meios::rpy<double>{quarter, 0.0, 0.0}, {1.0, 0.0, 0.5}));
    const rigid_pose composed = sdf_composed(outer, inner);
    check_near(composed.shift, 1.0, 3.0, 3.5);
    CHECK(angle_between(composed.turn, product(about_z(quarter), about_x(quarter))) < 1e-14);
    check_near(sdf_turned(composed.turn, {0.0, 1.0, 0.0}), 0.0, 0.0, 1.0);
    for(const rigid_pose &whole : {sdf_composed(composed, sdf_inverse(composed)), sdf_composed(sdf_inverse(composed), composed)})
    {
        check_near(whole.shift, 0.0, 0.0, 0.0);
        CHECK(angle_between(whole.turn, sdf_identity_pose().turn) < 1e-14);
    }
}

TEST_CASE("the length of a quaternion does not matter, however large or small", "[sdf][rigid]")
{
    for(const double size : {0.7071, 1e300, 1e-300, -3.0, std::numeric_limits<double>::denorm_min()})
    {
        CAPTURE(size);
        const rigid_pose half = sdf_rigid(written(meios::quaternion<double>{.w = size, .x = 0.0, .y = 0.0, .z = size}));
        CHECK(angle_between(half.turn, about_z(quarter)) < 1e-14);
        const rigid_pose whole = sdf_rigid(written(meios::quaternion<double>{size, size, size, size}));
        CHECK(angle_between(whole.turn, {{{0.0, 0.0, 1.0}, {1.0, 0.0, 0.0}, {0.0, 1.0, 0.0}}}) < 1e-14);
        CHECK(sdf_finite(sdf_transform(whole)));
    }
}

TEST_CASE("angles taken from a matrix give it back at every distance from a quarter turn of pitch", "[sdf][rigid]")
{
    std::mt19937_64 random(20240229);
    const auto drawn = [&random] { return (static_cast<double>(random() >> 11U) * 0x1p-53 - 0.5) * 2.0 * std::numbers::pi; };
    for(const double off : {1e-3, 1e-6, 1e-8, 1e-10, 9.9e-13, 1e-13, 2e-14, 9e-15, 5e-15, 1e-15, 1e-16, 0.0})
        for(const double pitch : {quarter - off, quarter + off, -quarter - off, -quarter + off})
        {
            double worst = 0.0;
            for(std::int32_t at = 0; at < 1000; ++at)
                worst = std::fmax(worst, error_after_extraction(sdf_rigid(written(meios::rpy<double>{drawn(), pitch, drawn()}))));
            CAPTURE(off, pitch);
            CHECK(worst < 1e-13);
        }
}

TEST_CASE("yaw is zero at a quarter turn of pitch, written or composed", "[sdf][rigid]")
{
    const rigid_pose eighth = sdf_rigid(written(meios::rpy<double>{0.0, quarter / 2.0, 0.0}));
    const rigid_pose turned = sdf_rigid(written(meios::rpy<double>{0.3, 0.0, 0.0}));
    CHECK(sdf_transform(sdf_rigid(written(meios::rpy<double>{0.4, quarter, 0.7}))).rotation.yaw == 0.0);
    CHECK(sdf_transform(sdf_rigid(written(meios::rpy<double>{0.4, -quarter, 0.7}))).rotation.yaw == 0.0);
    CHECK(sdf_transform(sdf_composed(eighth, sdf_composed(eighth, turned))).rotation.yaw == 0.0);
}

TEST_CASE("the largest numbers a pose can hold stay finite, and an infinite one is seen", "[sdf][rigid]")
{
    meios::authored_pose<double> huge = written(meios::rpy<double>{1.7e308, -1.7e308, 1.7e308}, {1.7e308, -1.7e308, 0.0});
    CHECK(sdf_finite(sdf_as_written(huge)));
    CHECK(sdf_finite(sdf_transform(sdf_rigid(huge))));
    huge.degrees = true;
    CHECK(sdf_finite(sdf_as_written(huge)));
    CHECK_FALSE(sdf_finite({{0.0, HUGE_VAL, 0.0}, {0.0, 0.0, 0.0}}));
    CHECK_FALSE(sdf_finite({{0.0, 0.0, 0.0}, {0.0, 0.0, std::nan("")}}));
}
