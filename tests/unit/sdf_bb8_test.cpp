#include "sdf_tree.h"
#include "sdf_placement.h"
#include "sdf_load_fixture.h"

#include <catch2/catch_test_macros.hpp>

#include <limits>
#include <string>
#include <vector>
#include <cstddef>
#include <numbers>
#include <variant>
#include <filesystem>

using meios::diagnostic_code;
using meios::extension_kind;
using names = std::vector<std::string>;

namespace
{

constexpr double endless = std::numeric_limits<double>::infinity();

const std::filesystem::path fixtures(MEIOS_SDF_FIXTURE_DIR);
const std::filesystem::path file = fixtures / "bb8" / "model.sdf";
const std::string bb8            = "{https://github.com/skrede/bb8-sim/sdf/1}";

struct expected_extension
{
    extension_kind kind;
    std::string placed;
    std::string tree;
    // What stands at its location.
    std::string marker;
};

const std::vector<expected_extension> extensions{
        {extension_kind::attribute, "source @ inertial:sphere:0:mass", bb8 + "source \"weighed\"", "weighed\""},
        {extension_kind::element, "source @ inertial:sphere:0:inertia/ixx", bb8 + "source kind='cad' file='shell.step'", "bb8:source kind"},
        {extension_kind::attribute, "source @ collision:sphere:0:geometry/sphere/radius", bb8 + "source \"datasheet\"", "datasheet\">0.259"},
        {extension_kind::element, "rolling_contact @ link:sphere:0:", bb8 + "rolling_contact plane='world' radius='0.259'", "bb8:rolling_contact"},
        {extension_kind::element, "sensor @ link:pendulum:0:",
         "sensor name='imu' type='imu' (update_rate \"200\") (imu (angular_velocity (x (noise type='gaussian' (mean \"0\") (stddev " + bb8 + "source='datasheet' \"0.0003\")))))",
         "sensor name"},
        {extension_kind::attribute, "source @ joint:drive:0:axis/limit/effort", bb8 + "source \"datasheet\"", "datasheet\">4.5"},
        {extension_kind::element, "actuator @ joint:drive:0:",
         bb8 + "actuator (" + bb8 + "dc_motor torque_constant='0.02' " + bb8 + "source='datasheet') (" + bb8 + "belt ratio='3') (" + bb8 + "backlash angle='0.01') (" + bb8 +
                 "driver model='BTS7960')",
         "bb8:actuator"},
        {extension_kind::element, "potentiometer @ joint:s2s:0:", bb8 + "potentiometer supply='5'", "bb8:potentiometer"}};

meios::sdf_load_options finding_the_package()
{
    meios::sdf_load_options opts;
    opts.package_roots = {fixtures};
    return opts;
}

meios::model<double> loaded()
{
    const load_outcome out = meios::load_sdf(file, finding_the_package());
    INFO((out ? "" : out.error().message));
    REQUIRE(whole(out));
    return out->robot;
}

template<typename Record>
names names_of(const std::vector<Record> &records)
{
    names out;
    for(const Record &one : records)
        out.push_back(one.name);
    return out;
}

void check_limits(const meios::joint<double> &item, const meios::joint_limits<double> &expected)
{
    const meios::joint_limits<double> &found = item.limits.value();
    CHECK((found.lower == expected.lower && found.upper == expected.upper && found.effort == expected.effort && found.velocity == expected.velocity));
    CHECK((found.lower_defaulted == expected.lower_defaulted && found.upper_defaulted == expected.upper_defaulted));
    CHECK((found.effort_defaulted == expected.effort_defaulted && found.velocity_defaulted == expected.velocity_defaulted));
}

void check_mesh(const meios::link<double> &item, const std::string &filename, const std::string &stored)
{
    REQUIRE(item.visuals.size() == 1);
    const auto *shape = std::get_if<meios::mesh<double>>(&item.visuals.front().geom.shape);
    REQUIRE(shape);
    CHECK(shape->filename == filename);
    CHECK(include_tree::read_file(shape->resolved_path.value()) == include_tree::read_file(fixtures / "bb8" / "meshes" / stored));
}

struct placeless_sink : noting_sink
{
    void on_floating_root(const meios::floating_root<double> &) = delete;
};

static_assert(!meios::takes_floating_roots<placeless_sink>);

}

TEST_CASE("the links, joints and frames of a simulator's description are those of the document", "[sdf][bb8]")
{
    const meios::model<double> robot = loaded();
    CHECK(robot.name == "bb8");
    CHECK(names_of(robot.links) == names{"sphere", "carrier", "pendulum"});
    CHECK(names_of(robot.joints) == names{"drive", "s2s"});
    CHECK(names_of(robot.frames) == names{"__model__", "sphere", "carrier", "pendulum", "drive", "s2s"});
    CHECK(robot.topo.parent_of == std::vector<int>{-1, 0, 1});
    CHECK(robot.topo.joint_of == std::vector<int>{-1, 0, 1});
    CHECK(robot.topo.roots == std::vector<int>{0});
    const auto &[origin, mass, tensor, authored] = robot.links.front().body.value();
    CHECK((mass == 1.2 && tensor.ixx == 0.05 && tensor.iyy == 0.05 && tensor.izz == 0.05));
    CHECK((tensor.ixy == 0.0 && tensor.ixz == 0.0 && tensor.iyz == 0.0));
    CHECK(std::get<meios::sphere<double>>(robot.links.front().collisions.at(0).geom.shape).radius == 0.259);
}

TEST_CASE("the joints of a simulator's description have the axes, limits and places of the document", "[sdf][bb8]")
{
    const meios::model<double> robot  = loaded();
    const meios::joint<double> &drive = robot.joints.at(0);
    const meios::joint<double> &s2s   = robot.joints.at(1);
    CHECK((drive.kind == meios::joint_kind::continuous && drive.parent == "sphere" && drive.child == "carrier"));
    CHECK((s2s.kind == meios::joint_kind::revolute && s2s.parent == "carrier" && s2s.child == "pendulum"));
    CHECK((drive.axis.x == 0.0 && drive.axis.y == 1.0 && drive.axis.z == 0.0));
    CHECK((s2s.axis.x == 1.0 && s2s.axis.y == 0.0 && s2s.axis.z == 0.0));
    check_limits(drive, {-endless, endless, 4.5, endless, true, true, false, true});
    check_limits(s2s, {-0.5, 0.5, endless, endless, false, false, true, true});
    check_at(drive.origin, {0.0, 0.0, 0.0}, about_z(0.0));
    check_at(s2s.origin, {0.0, 0.0, -0.1}, about_z(0.0));
}

TEST_CASE("the body that rolls is the one floating root, at the pose of the model followed by its own", "[sdf][bb8]")
{
    const meios::model<double> robot = loaded();
    REQUIRE(robot.floating_roots.size() == 1);
    const meios::floating_root<double> &root = robot.floating_roots.front();
    CHECK(root.link == "sphere");
    check_at(root.initial, {1.0, 2.0, 0.259}, about_z(std::numbers::pi / 2.0));
    CHECK(root.origin_loc.value().line == 6);
    const auto &[relative_to, shift, rotation, degrees, loc] = root.authored.value();
    CHECK((relative_to.empty() && !degrees && loc.line == 7));
    CHECK((shift.x == 0.0 && shift.y == 0.0 && shift.z == 0.259));
    const meios::rpy<double> turn = std::get<meios::rpy<double>>(rotation);
    CHECK((turn.roll == 0.0 && turn.pitch == 0.0 && turn.yaw == 0.0));
}

TEST_CASE("what a simulator adds arrives whole, each part with the value or the body it belongs to", "[sdf][bb8]")
{
    const std::string text = include_tree::read_file(file);
    sdf_reading held{};
    held.sink.extensions = loaded().extensions;
    const names anchors  = placed(held);
    REQUIRE(anchors.size() == extensions.size());
    for(std::size_t at = 0; at < extensions.size(); ++at)
    {
        const meios::extension &found = held.sink.extensions[at];
        CHECK(anchors[at] == extensions[at].placed);
        CHECK(found.kind == extensions[at].kind);
        CHECK(written(found) == extensions[at].tree);
        CHECK(spot(found.loc) == spot(text, extensions[at].marker));
        CHECK(found.loc.file == file);
    }
}

TEST_CASE("a mesh beside the description and one named by its package are both found", "[sdf][bb8]")
{
    const meios::model<double> robot = loaded();
    check_mesh(robot.links.at(0), "meshes/shell.stl", "shell.stl");
    check_mesh(robot.links.at(2), "model://bb8/meshes/pendulum.stl", "pendulum.stl");
}

TEST_CASE("a sink that takes no floating roots is told that the place of the rolling body is lost", "[sdf][bb8]")
{
    placeless_sink sink;
    const meios::load_summary summary = meios::load_sdf_into(file, finding_the_package(), sink);
    CHECK(summary.claims == meios::all_claims);
    REQUIRE(summary.diagnostics.size() == 1);
    CHECK(summary.diagnostics.front().code == diagnostic_code::undelivered_data);
    CHECK(summary.diagnostics.front().message == "1 floating root not delivered: the sink has no on_floating_root, so its place in the world is lost");
    REQUIRE_FALSE(sink.calls.empty());
    CHECK(sink.calls.back() == "finish");
}

TEST_CASE("without a root that holds the package the description is refused at the mesh that names it", "[sdf][bb8]")
{
    const load_outcome out = meios::load_sdf(file);
    REQUIRE_FALSE(out.has_value());
    CHECK(out.error().code == diagnostic_code::unresolved_asset);
    CHECK(out.error().loc.line == 33);
    CHECK(out.error().diagnostics.size() == 1);

    noting_sink sink;
    const meios::load_summary summary = meios::load_sdf_into(file, meios::sdf_load_options{}, sink);
    CHECK(sink.calls.empty());
    REQUIRE(summary.diagnostics.size() == 1);
    CHECK(summary.diagnostics.front().code == diagnostic_code::unresolved_asset);
    CHECK(summary.diagnostics.front().loc.line == 33);
}
