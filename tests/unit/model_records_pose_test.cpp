#include <meios/records/authored_pose.h>

#include <catch2/catch_test_macros.hpp>

#include <variant>

TEST_CASE("an authored pose keeps a quaternion in the order it was written", "[model][records]")
{
    const meios::authored_pose<double> pose{
        .relative_to = "base",
        .translation = { .x = 0.5, .y = 0.0, .z = 0.25 },
        .rotation = meios::quaternion<double>{ .w = 1.0, .x = 0.0, .y = 0.0, .z = 0.0 },
        .degrees = false,
        .loc = { .file = "bb8.sdf", .line = 7, .column = 5 },
    };

    REQUIRE(pose.relative_to == "base");
    REQUIRE(pose.translation.z == 0.25);
    REQUIRE(std::holds_alternative<meios::quaternion<double>>(pose.rotation));
    REQUIRE(std::get<meios::quaternion<double>>(pose.rotation).w == 1.0);
    REQUIRE(std::get<meios::quaternion<double>>(pose.rotation).x == 0.0);
    REQUIRE_FALSE(pose.degrees);
    REQUIRE(pose.loc.line == 7);
}

TEST_CASE("a value-initialized authored pose is an unrotated origin in the default frame", "[model][records]")
{
    const meios::authored_pose<double> pose{};

    REQUIRE(pose.relative_to.empty());
    REQUIRE(pose.translation.x == 0.0);
    REQUIRE(pose.translation.y == 0.0);
    REQUIRE(pose.translation.z == 0.0);
    REQUIRE(std::holds_alternative<meios::rpy<double>>(pose.rotation));
    REQUIRE(std::get<meios::rpy<double>>(pose.rotation).yaw == 0.0);
    REQUIRE_FALSE(pose.degrees);
}
