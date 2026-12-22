#include <meios/records/frame.h>
#include <meios/records/floating_root.h>

#include <catch2/catch_test_macros.hpp>

TEST_CASE("an explicit frame on a body keeps an identity offset", "[model][records]")
{
    meios::frame<double> sensor{};
    sensor.name = "camera_mount";
    sensor.kind = meios::frame_kind::explicit_frame;
    sensor.body = "base";
    sensor.offset = meios::transform<double>{};

    REQUIRE(sensor.name == "camera_mount");
    REQUIRE(sensor.kind == meios::frame_kind::explicit_frame);
    REQUIRE(sensor.body == "base");
    REQUIRE(sensor.offset.translation.x == 0.0);
    REQUIRE(sensor.offset.rotation.yaw == 0.0);
    REQUIRE_FALSE(sensor.authored.has_value());
    REQUIRE_FALSE(sensor.origin_loc.has_value());
}

TEST_CASE("a floating root keeps its link and its initial placement", "[model][records]")
{
    meios::floating_root<double> root{};
    root.link = "chassis";
    root.initial.translation.z = 0.5;

    REQUIRE(root.link == "chassis");
    REQUIRE(root.initial.translation.z == 0.5);
    REQUIRE_FALSE(root.authored.has_value());
    REQUIRE_FALSE(root.origin_loc.has_value());
}

TEST_CASE("value-initialized frame and floating root records hold nothing", "[model][records]")
{
    const meios::frame<double> blank_frame{};
    const meios::floating_root<double> blank_root{};

    REQUIRE(blank_frame.name.empty());
    REQUIRE(blank_frame.kind == meios::frame_kind::model);
    REQUIRE(blank_frame.body.empty());
    REQUIRE_FALSE(blank_frame.authored.has_value());
    REQUIRE_FALSE(blank_frame.origin_loc.has_value());
    REQUIRE(blank_root.link.empty());
    REQUIRE_FALSE(blank_root.authored.has_value());
    REQUIRE_FALSE(blank_root.origin_loc.has_value());
}
