#include <meios/records/robot_info.h>
#include <meios/records/material.h>
#include <meios/records/geometry.h>
#include <meios/records/inertial.h>
#include <meios/records/extension.h>
#include <meios/records/visual.h>
#include <meios/records/collision.h>
#include <meios/records/link.h>
#include <meios/records/joint.h>
#include <meios/records/joint_extras.h>
#include <meios/records/loop_constraint.h>

#include <meios/model/model.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <variant>
#include <optional>
#include <type_traits>

static_assert(std::is_aggregate_v<meios::extension>);
static_assert(std::is_aggregate_v<meios::robot_info>);
static_assert(std::is_aggregate_v<meios::material<double>>);
static_assert(std::is_aggregate_v<meios::material<float>>);
static_assert(std::is_aggregate_v<meios::geometry<double>>);
static_assert(std::is_aggregate_v<meios::geometry<float>>);
static_assert(std::is_aggregate_v<meios::inertial<double>>);
static_assert(std::is_aggregate_v<meios::inertial<float>>);
static_assert(std::is_aggregate_v<meios::visual<double>>);
static_assert(std::is_aggregate_v<meios::visual<float>>);
static_assert(std::is_aggregate_v<meios::collision<double>>);
static_assert(std::is_aggregate_v<meios::collision<float>>);
static_assert(std::is_aggregate_v<meios::link<double>>);
static_assert(std::is_aggregate_v<meios::link<float>>);
static_assert(std::is_aggregate_v<meios::joint<double>>);
static_assert(std::is_aggregate_v<meios::joint<float>>);
static_assert(std::is_aggregate_v<meios::joint_limits<double>>);
static_assert(std::is_aggregate_v<meios::mimic>);
static_assert(std::is_aggregate_v<meios::dynamics<double>>);
static_assert(std::is_aggregate_v<meios::safety_controller<double>>);
static_assert(std::is_aggregate_v<meios::calibration<double>>);
static_assert(std::is_aggregate_v<meios::loop_constraint<double>>);

static_assert(
    std::is_same_v<decltype(meios::inertial<double>{}.origin), meios::transform<double>>);
static_assert(
    std::is_same_v<decltype(meios::inertial<double>{}.tensor), meios::inertia<double>>);

namespace
{

template <typename Record>
concept holds_extensions = requires(const Record &record) { record.extensions; };

}

TEST_CASE("geometry value-inits to a default-constructible first alternative", "[model][records]")
{
    const meios::geometry<double> geom{};
    REQUIRE(geom.shape.index() == 0);
    REQUIRE(std::holds_alternative<meios::mesh<double>>(geom.shape));
}

TEST_CASE("a geometry variant is visitable across all four shapes", "[model][records]")
{
    const meios::geometry<double> shapes[] = {
        { .shape = meios::mesh<double>{ .filename = "arm.stl", .scale = { .x = 1.0, .y = 1.0, .z = 1.0 } } },
        { .shape = meios::box<double>{ .size = { .x = 1.0, .y = 2.0, .z = 3.0 } } },
        { .shape = meios::cylinder<double>{ .radius = 0.5, .length = 2.0 } },
        { .shape = meios::sphere<double>{ .radius = 0.25 } },
    };

    int visited = 0;
    for (const auto& geom : shapes)
    {
        std::visit([&visited](const auto&) { ++visited; }, geom.shape);
    }
    REQUIRE(visited == 4);
    REQUIRE(std::holds_alternative<meios::mesh<double>>(shapes[0].shape));
    REQUIRE(std::holds_alternative<meios::box<double>>(shapes[1].shape));
    REQUIRE(std::holds_alternative<meios::cylinder<double>>(shapes[2].shape));
    REQUIRE(std::holds_alternative<meios::sphere<double>>(shapes[3].shape));
}

TEST_CASE("a link aggregate-inits with one visual and one collision", "[model][records]")
{
    const meios::link<double> arm{
        .name = "arm",
        .visuals = { { .origin = {},
                       .geom = { .shape = meios::box<double>{ .size = { .x = 1.0, .y = 2.0, .z = 3.0 } } },
                       .material_ref = std::string{ "steel" } } },
        .collisions = { { .origin = {},
                          .geom = { .shape = meios::box<double>{ .size = { .x = 1.0, .y = 2.0, .z = 3.0 } } } } },
    };

    REQUIRE(arm.name == "arm");
    REQUIRE_FALSE(arm.body.has_value());
    REQUIRE(arm.visuals.size() == 1);
    REQUIRE(arm.collisions.size() == 1);
    REQUIRE(arm.visuals.front().material_ref == "steel");
    REQUIRE(std::holds_alternative<meios::box<double>>(arm.visuals.front().geom.shape));
}

TEST_CASE("all seven joint kinds are distinct with absent optionals by default", "[model][records]")
{
    const meios::joint_kind kinds[] = {
        meios::joint_kind::fixed,      meios::joint_kind::revolute,
        meios::joint_kind::continuous, meios::joint_kind::prismatic,
        meios::joint_kind::floating,   meios::joint_kind::planar,
        meios::joint_kind::ball,
    };

    for (std::size_t i = 0; i < std::size(kinds); ++i)
    {
        for (std::size_t j = i + 1; j < std::size(kinds); ++j)
        {
            REQUIRE(kinds[i] != kinds[j]);
        }
    }

    const meios::joint<double> j{ .name = "shoulder",
                                  .kind = meios::joint_kind::revolute,
                                  .parent = "base",
                                  .child = "arm",
                                  .origin = {},
                                  .axis = { .x = 0.0, .y = 0.0, .z = 1.0 } };
    REQUIRE(j.parent == "base");
    REQUIRE(j.child == "arm");
    REQUIRE_FALSE(j.limits.has_value());
    REQUIRE_FALSE(j.couple.has_value());
    REQUIRE_FALSE(j.dyn.has_value());
    REQUIRE_FALSE(j.safety.has_value());
    REQUIRE_FALSE(j.calib.has_value());
    REQUIRE_FALSE(j.closes_loop);
}

TEST_CASE("a value-initialized joint limit reads every bound as written", "[model][records]")
{
    const meios::joint_limits<double> lim{};
    REQUIRE_FALSE(lim.lower_defaulted);
    REQUIRE_FALSE(lim.upper_defaulted);
    REQUIRE_FALSE(lim.effort_defaulted);
    REQUIRE_FALSE(lim.velocity_defaulted);

    const meios::joint_limits<double> named{ .lower = -1.0, .upper = 1.0, .effort = 10.0, .velocity = 2.0,
                                             .lower_defaulted = false, .upper_defaulted = true,
                                             .effort_defaulted = false, .velocity_defaulted = false };
    REQUIRE(named.velocity == 2.0);
    REQUIRE(named.upper_defaulted);
    REQUIRE_FALSE(named.velocity_defaulted);
}

TEST_CASE("only the model holds extensions, empty when value-initialized", "[model][records]")
{
    STATIC_REQUIRE_FALSE(holds_extensions<meios::robot_info>);
    STATIC_REQUIRE_FALSE(holds_extensions<meios::link<double>>);
    STATIC_REQUIRE_FALSE(holds_extensions<meios::joint<double>>);
    STATIC_REQUIRE(holds_extensions<meios::model<double>>);

    const meios::model<double> robot{};
    REQUIRE(robot.extensions.empty());
}

TEST_CASE("an extension keys its element and attributes by namespace and local name", "[model][records]")
{
    const meios::extension camera{
        .ns = "https://example.org/sensors",
        .local = "camera",
        .attributes = { { .ns = "https://example.org/sensors", .local = "rate", .value = "30" } },
        .anchor = { .owner = meios::extension_owner::link, .name = "camera_link", .index = 0, .path = "camera" },
    };

    REQUIRE(camera.ns == "https://example.org/sensors");
    REQUIRE(camera.local == "camera");
    REQUIRE(camera.attributes.size() == 1);
    REQUIRE(camera.attributes.front().ns == "https://example.org/sensors");
    REQUIRE(camera.attributes.front().local == "rate");
    REQUIRE(camera.attributes.front().value == "30");
    REQUIRE(camera.anchor.owner == meios::extension_owner::link);
    REQUIRE(camera.anchor.name == "camera_link");
}

TEST_CASE("an inertial carries an un-baked transform origin and a named tensor", "[model][records]")
{
    const meios::inertial<double> body{
        .origin = { .translation = { .x = 0.0, .y = 0.0, .z = 0.1 }, .rotation = {} },
        .mass = 2.0,
        .tensor = { .ixx = 1.0, .ixy = 0.0, .ixz = 0.0, .iyy = 2.0, .iyz = 0.0, .izz = 3.0 },
    };
    REQUIRE(body.origin.translation.z == 0.1);
    REQUIRE(body.mass == 2.0);
    REQUIRE(body.tensor.izz == 3.0);
}
