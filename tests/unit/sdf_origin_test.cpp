#include "sdf_fixture.h"
#include "rotation_matrix.h"

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <string>
#include <vector>
#include <numbers>
#include <variant>
#include <optional>

namespace
{

constexpr double quarter = std::numbers::pi / 2.0;

struct placement
{
    meios::transform<double> origin;
    std::optional<meios::authored_pose<double>> authored;
};

struct part
{
    std::string before;
    std::string after;
    placement (*of)(const meios::link<double> &);
};

placement of_visual(const meios::link<double> &link)
{
    return {link.visuals.at(0).origin, link.visuals.at(0).authored};
}

placement of_collision(const meios::link<double> &link)
{
    return {link.collisions.at(0).origin, link.collisions.at(0).authored};
}

placement of_inertial(const meios::link<double> &link)
{
    return {link.body.value().origin, link.body.value().authored};
}

const std::vector<part> &parts()
{
    static const std::vector<part> all = {
            {"<visual name=\"shell\">", whole_geometry + "</visual>", of_visual},
            {"<collision name=\"hull\">", whole_geometry + "</collision>", of_collision},
            {"<inertial>", whole_inertial.substr(std::string("<inertial>").size()), of_inertial},
    };
    return all;
}

// The pose is on line 2.
placement placed_with(const part &one, const std::string &pose)
{
    CAPTURE(one.before, pose);
    const sdf_reading out = read_sdf(in_link(one.before + '\n' + pose + one.after));
    REQUIRE(out.records.empty());
    REQUIRE(out.sink.links.size() == 1);
    return one.of(out.sink.links.front());
}

void check_shift(const meios::vector3<double> &shift, double x, double y, double z)
{
    CHECK(shift.x == x);
    CHECK(shift.y == y);
    CHECK(shift.z == z);
}

void check_angles(const meios::rpy<double> &angles, double roll, double pitch, double yaw)
{
    CHECK(angles.roll == roll);
    CHECK(angles.pitch == pitch);
    CHECK(angles.yaw == yaw);
}

std::string quaternion(const std::string &text)
{
    return "<pose rotation_format=\"quat_xyzw\">" + text + "</pose>";
}

}

TEST_CASE("a pose in radians is the origin as written, and is kept beside it", "[sdf][origin]")
{
    for(const part &one : parts())
    {
        const placement at = placed_with(one, "<pose>1 2 3 0.1 0.2 0.3</pose>");
        check_shift(at.origin.translation, 1.0, 2.0, 3.0);
        check_angles(at.origin.rotation, 0.1, 0.2, 0.3);
        REQUIRE(at.authored);
        check_shift(at.authored->translation, 1.0, 2.0, 3.0);
        check_angles(std::get<meios::rpy<double>>(at.authored->rotation), 0.1, 0.2, 0.3);
        CHECK_FALSE(at.authored->degrees);
        CHECK(at.authored->relative_to.empty());
        CHECK(at.authored->loc.line == 2);
    }
}

TEST_CASE("a pose in degrees turns by them and is kept in them", "[sdf][origin]")
{
    for(const part &one : parts())
    {
        const placement at = placed_with(one, "<pose degrees=\"true\">0 0 0 90 0 0</pose>");
        CHECK(angle_between(turned_by(at.origin.rotation), about_x(quarter)) < 1e-14);
        REQUIRE(at.authored);
        check_angles(std::get<meios::rpy<double>>(at.authored->rotation), 90.0, 0.0, 0.0);
        CHECK(at.authored->degrees);
    }
}

TEST_CASE("a quaternion is read with w last and kept as one", "[sdf][origin]")
{
    for(const part &one : parts())
    {
        const placement at = placed_with(one, quaternion("0 0 0 0 0 0.7071067811865476 0.7071067811865476"));
        CHECK(angle_between(turned_by(at.origin.rotation), about_z(quarter)) < 1e-14);
        REQUIRE(at.authored);
        const meios::quaternion<double> written = std::get<meios::quaternion<double>>(at.authored->rotation);
        CHECK(written.w == 0.7071067811865476);
        CHECK(written.x == 0.0);
        CHECK(written.y == 0.0);
        CHECK(written.z == 0.7071067811865476);
        CHECK_FALSE(at.authored->degrees);
    }
}

// The row of a roll of 0.1, a pitch of 0.2 and a yaw of 0.3 in the worked values of the rotation reference.
TEST_CASE("one rotation in three spellings gives one origin", "[sdf][origin]")
{
    const matrix worked = {{{0.9362933635841992, -0.2750958473182437, 0.21835066314633442},
                            {0.28962947762551555, 0.9564250858492325, -0.036957013524625076},
                            {-0.19866933079506122, 0.09784339500725571, 0.975170327201816}}};
    for(const part &one : parts())
        for(const std::string &pose :
            {std::string("<pose>4 5 6 0.1 0.2 0.3</pose>"), std::string("<pose degrees=\"true\">4 5 6 5.729577951308232 11.459155902616464 17.188733853924695</pose>"),
             quaternion("4 5 6 0.034270798550482096 0.10602051106179562 0.1435721750273919 0.9833474432563558")})
        {
            CAPTURE(one.before, pose);
            const placement at = placed_with(one, pose);
            check_shift(at.origin.translation, 4.0, 5.0, 6.0);
            CHECK(angle_between(turned_by(at.origin.rotation), worked) < 1e-14);
        }
}

TEST_CASE("a quaternion of another length turns like one of unit length and is kept as written", "[sdf][origin]")
{
    for(const part &one : parts())
    {
        const placement at = placed_with(one, quaternion("0 0 0 0 0 0.7071 0.7071"));
        CHECK(angle_between(turned_by(at.origin.rotation), about_z(quarter)) < 1e-14);
        REQUIRE(at.authored);
        const meios::quaternion<double> written = std::get<meios::quaternion<double>>(at.authored->rotation);
        CHECK(written.w == 0.7071);
        CHECK(written.z == 0.7071);
    }
}

TEST_CASE("angles past a quarter turn of pitch are not written in another way", "[sdf][origin]")
{
    for(const part &one : parts())
        check_angles(placed_with(one, "<pose>0 0 0 7 2 -4</pose>").origin.rotation, 7.0, 2.0, -4.0);
}

TEST_CASE("a part without a pose stands at the identity, and only a written pose is kept", "[sdf][origin]")
{
    for(const part &one : parts())
    {
        const placement none = placed_with(one, "");
        CHECK_FALSE(none.authored);
        const placement blank = placed_with(one, "<pose/>");
        REQUIRE(blank.authored);
        check_angles(std::get<meios::rpy<double>>(blank.authored->rotation), 0.0, 0.0, 0.0);
        const placement turn = placed_with(one, quaternion(""));
        REQUIRE(turn.authored);
        CHECK(std::get<meios::quaternion<double>>(turn.authored->rotation).w == 1.0);
        for(const placement &at : {none, blank, turn})
        {
            check_shift(at.origin.translation, 0.0, 0.0, 0.0);
            check_angles(at.origin.rotation, 0.0, 0.0, 0.0);
        }
    }
}

TEST_CASE("the tensor of a turned inertial stays as written", "[sdf][origin]")
{
    const std::string inertia = "<mass>2</mass><inertia><ixx>1</ixx><ixy>0.1</ixy><ixz>0.2</ixz><iyy>1.5</iyy><iyz>0.3</iyz><izz>2</izz></inertia>";
    const sdf_reading out     = read_sdf(in_link("<inertial><pose>1 0 0 0.4 0.5 0.6</pose>" + inertia + "</inertial>"));
    REQUIRE(out.sink.links.size() == 1);
    const meios::inertia<double> &tensor = out.sink.links.front().body.value().tensor;
    CHECK(std::array{tensor.ixx, tensor.ixy, tensor.ixz, tensor.iyy, tensor.iyz, tensor.izz} == std::array{1.0, 0.1, 0.2, 1.5, 0.3, 2.0});
}
