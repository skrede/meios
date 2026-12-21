#include <meios/records/extension.h>
#include <meios/records/loop_constraint.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <type_traits>

static_assert(std::is_aggregate_v<meios::extension_attribute>);
static_assert(std::is_aggregate_v<meios::extension_node>);
static_assert(std::is_aggregate_v<meios::extension_anchor>);
static_assert(std::is_aggregate_v<meios::extension>);

namespace
{

const std::string bb8 = "https://example.org/bb8";

meios::extension bb8_drive()
{
    const meios::extension_node gear{ .ns = bb8, .local = "gear", .text = "42",
                                      .loc = { .file = "bb8.urdf", .line = 14, .column = 9 } };
    const meios::extension_node motor{ .ns = bb8, .local = "motor", .children = { gear },
                                       .loc = { .file = "bb8.urdf", .line = 13, .column = 7 } };
    return meios::extension{
        .kind = meios::extension_kind::element,
        .ns = bb8,
        .local = "drive",
        .attributes = { { .ns = "", .local = "mode", .value = "roll",
                          .loc = { .file = "bb8.urdf", .line = 12, .column = 12 } } },
        .children = { motor },
        .text = "",
        .loc = { .file = "bb8.urdf", .line = 12, .column = 5 },
        .anchor = { .owner = meios::extension_owner::link, .name = "wheel", .index = 0, .path = "drive" },
    };
}

void require_attribute(const meios::extension &ext)
{
    REQUIRE(ext.attributes.size() == 1);
    REQUIRE(ext.attributes.front().ns.empty());
    REQUIRE(ext.attributes.front().local == "mode");
    REQUIRE(ext.attributes.front().value == "roll");
    REQUIRE(ext.attributes.front().loc.line == 12);
    REQUIRE(ext.attributes.front().loc.column == 12);
}

void require_tree(const meios::extension &ext)
{
    REQUIRE(ext.children.size() == 1);
    const meios::extension_node &motor = ext.children.front();
    REQUIRE(motor.ns == bb8);
    REQUIRE(motor.local == "motor");
    REQUIRE(motor.attributes.empty());
    REQUIRE(motor.text.empty());
    REQUIRE(motor.loc.line == 13);
    REQUIRE(motor.children.size() == 1);
    const meios::extension_node &gear = motor.children.front();
    REQUIRE(gear.ns == bb8);
    REQUIRE(gear.local == "gear");
    REQUIRE(gear.text == "42");
    REQUIRE(gear.children.empty());
    REQUIRE(gear.loc.file == "bb8.urdf");
    REQUIRE(gear.loc.line == 14);
    REQUIRE(gear.loc.column == 9);
}

}

TEST_CASE("an extension three levels deep builds, copies and reads back", "[model][records]")
{
    const meios::extension original = bb8_drive();
    const meios::extension copy = original;

    REQUIRE(copy.kind == meios::extension_kind::element);
    REQUIRE(copy.ns == bb8);
    REQUIRE(copy.local == "drive");
    REQUIRE(copy.text.empty());
    REQUIRE(copy.loc.file == "bb8.urdf");
    REQUIRE(copy.loc.line == 12);
    REQUIRE(copy.loc.column == 5);
    REQUIRE(copy.anchor.owner == meios::extension_owner::link);
    REQUIRE(copy.anchor.name == "wheel");
    REQUIRE(copy.anchor.index == 0);
    REQUIRE(copy.anchor.path == "drive");
    require_attribute(copy);
    require_tree(copy);
    require_tree(original);
}

TEST_CASE("a foreign attribute on a standard element is an extension of kind attribute", "[model][records]")
{
    const meios::extension mass_unit{
        .kind = meios::extension_kind::attribute,
        .ns = bb8,
        .local = "unit",
        .text = "kg",
        .anchor = { .owner = meios::extension_owner::inertial, .name = "body", .index = 0, .path = "inertial/mass" },
    };

    REQUIRE(mass_unit.kind == meios::extension_kind::attribute);
    REQUIRE(mass_unit.ns == bb8);
    REQUIRE(mass_unit.local == "unit");
    REQUIRE(mass_unit.text == "kg");
    REQUIRE(mass_unit.attributes.empty());
    REQUIRE(mass_unit.children.empty());
    REQUIRE(mass_unit.anchor.owner == meios::extension_owner::inertial);
    REQUIRE(mass_unit.anchor.name == "body");
    REQUIRE(mass_unit.anchor.path == "inertial/mass");
}

TEST_CASE("a value-initialized extension is an empty element anchored to the robot", "[model][records]")
{
    const meios::extension ext{};

    REQUIRE(ext.kind == meios::extension_kind::element);
    REQUIRE(ext.ns.empty());
    REQUIRE(ext.local.empty());
    REQUIRE(ext.text.empty());
    REQUIRE(ext.attributes.empty());
    REQUIRE(ext.children.empty());
    REQUIRE(ext.anchor.owner == meios::extension_owner::robot);
    REQUIRE(ext.anchor.name.empty());
    REQUIRE(ext.anchor.index == 0);
    REQUIRE(ext.anchor.path.empty());
}

TEST_CASE("a value-initialized loop constraint is a weld", "[model][records]")
{
    const meios::loop_constraint<double> loop{};

    REQUIRE(loop.kind == meios::loop_kind::fixed);
    REQUIRE(loop.joint.empty());
    REQUIRE(loop.parent.empty());
    REQUIRE(loop.child.empty());
}

TEST_CASE("a hinge loop constraint names its joint, axis and both offsets", "[model][records]")
{
    const meios::loop_constraint<double> hinge{
        .parent = "crank",
        .child = "rocker",
        .joint = "coupler_pin",
        .kind = meios::loop_kind::hinge,
        .axis = { .x = 0.0, .y = 0.0, .z = 1.0 },
        .parent_offset = { .translation = { .x = 0.5, .y = 0.0, .z = 0.0 }, .rotation = {} },
        .child_offset = { .translation = { .x = -0.25, .y = 0.0, .z = 0.0 }, .rotation = { .roll = 0.0, .pitch = 0.0, .yaw = 1.5 } },
    };

    REQUIRE(hinge.parent == "crank");
    REQUIRE(hinge.child == "rocker");
    REQUIRE(hinge.joint == "coupler_pin");
    REQUIRE(hinge.kind == meios::loop_kind::hinge);
    REQUIRE(hinge.axis.z == 1.0);
    REQUIRE(hinge.parent_offset.translation.x == 0.5);
    REQUIRE(hinge.child_offset.translation.x == -0.25);
    REQUIRE(hinge.child_offset.rotation.yaw == 1.5);
}
