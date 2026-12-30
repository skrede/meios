#include "sdf_fixture.h"
#include "sdf_placement.h"

#include <meios/sdf.h>
#include <meios/model.h>

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <string>
#include <vector>
#include <cstddef>
#include <fstream>
#include <iterator>
#include <algorithm>
#include <filesystem>

using names          = std::vector<std::string>;
using chain_recorder = meios::pod_recorder<meios::closed_chain<double>>;

namespace
{

// The pitch angles of the assembled linkage and the lengths of its links, as the document states them.
constexpr double rocker_pitch   = 0.368989441111603;
constexpr double coupler_pitch  = 0.181279708531571;
constexpr double rocker_length  = 2.0;
constexpr double coupler_length = 4.8;

const std::filesystem::path file = std::filesystem::path(MEIOS_SDF_FIXTURE_DIR) / "four_bar" / "four_bar.sdf";

sdf_recorder pushed()
{
    sdf_recorder sink;
    const meios::load_summary summary = meios::load_sdf_into(file, meios::sdf_load_options{}, sink);
    CHECK(summary.diagnostics.empty());
    CHECK(summary.claims == meios::all_claims);
    REQUIRE(sink.loops.size() == 1);
    return sink;
}

template<typename Record>
names names_of(const std::vector<Record> &records)
{
    names out;
    for(const Record &one : records)
        out.push_back(one.name);
    return out;
}

bool near(const meios::vector3<double> &found, const meios::vector3<double> &expected)
{
    return std::abs(found.x - expected.x) < 1e-9 && std::abs(found.y - expected.y) < 1e-9 && std::abs(found.z - expected.z) < 1e-9;
}

// Follows the joints that hold a link up to the world, as a sink does that knows no loops.
placement in_world(const std::vector<meios::joint<double>> &joints, const std::string &link)
{
    placement out{about_y(0.0), {0.0, 0.0, 0.0}};
    const auto holding = [&joints](const std::string &held)
    { return std::ranges::find_if(joints, [&held](const meios::joint<double> &one) { return one.child == held && !one.closes_loop; }); };
    for(auto at = holding(link); at != joints.end(); at = holding(at->parent))
        out = composed(placed_by(at->origin), out);
    return out;
}

}

TEST_CASE("the links and joints of a four-bar linkage arrive as a tree, and then the joint that closes it and its loop", "[sdf][four_bar]")
{
    CHECK(pushed().calls ==
          names{"robot four_bar", "link ground", "link driver", "link coupler", "link rocker", "link world", "joint world_ground_weld", "joint world_driver", "joint world_rocker",
                "joint driver_coupler", "joint coupler_rocker", "loop coupler_rocker", "finish"});
}

TEST_CASE("only the last joint of a four-bar linkage closes a loop, and it stays a joint with its limits", "[sdf][four_bar]")
{
    const sdf_recorder out = pushed();
    REQUIRE(out.joints.size() == 5);
    CHECK(std::ranges::count(out.joints, true, &meios::joint<double>::closes_loop) == 1);
    const meios::joint<double> &closing = out.joints.back();
    CHECK((closing.name == "coupler_rocker" && closing.closes_loop && closing.kind == meios::joint_kind::revolute));
    CHECK((closing.parent == "coupler" && closing.child == "rocker"));
    CHECK((closing.limits.value().effort == 0.0 && !closing.limits->effort_defaulted && closing.limits->velocity_defaulted));
    CHECK(near(closing.axis, {0.0, -1.0, 0.0}));
}

TEST_CASE("the loop of a four-bar linkage is a hinge at the end of the coupler and at the end of the rocker", "[sdf][four_bar]")
{
    const sdf_recorder out                       = pushed();
    const meios::loop_constraint<double> &closed = out.loops.front();
    CHECK((closed.joint == "coupler_rocker" && closed.parent == "coupler" && closed.child == "rocker"));
    CHECK(closed.kind == meios::loop_kind::hinge);
    CHECK(near(closed.axis, {0.0, -1.0, 0.0}));
    CHECK(near(closed.parent_offset.translation, {coupler_length, 0.0, 0.0}));
    CHECK(angle_between(turned_by(closed.parent_offset.rotation), about_y(0.550269149643174)) < 1e-9);
    CHECK(near(closed.child_offset.translation, {0.0, 0.0, rocker_length}));
    CHECK(angle_between(turned_by(closed.child_offset.rotation), about_y(0.0)) < 1e-9);
}

TEST_CASE("both ways round a four-bar linkage lead to one closing point", "[sdf][four_bar]")
{
    const sdf_recorder out                       = pushed();
    const meios::loop_constraint<double> &closed = out.loops.front();
    const placement by_coupler                   = composed(in_world(out.joints, closed.parent), placed_by(closed.parent_offset));
    const placement by_rocker                    = composed(in_world(out.joints, closed.child), placed_by(closed.child_offset));
    CHECK(near(by_coupler.shift, {-2.0 + coupler_length * std::cos(coupler_pitch), 0.0, 1.0 + coupler_length * std::sin(coupler_pitch)}));
    CHECK(near(by_rocker.shift, {2.0 + rocker_length * std::sin(rocker_pitch), 0.0, rocker_length * std::cos(rocker_pitch)}));
    CHECK(near(by_coupler.shift, by_rocker.shift));
    CHECK(angle_between(by_coupler.turn, about_y(rocker_pitch)) < 1e-9);
    CHECK(angle_between(by_rocker.turn, about_y(rocker_pitch)) < 1e-9);
}

TEST_CASE("a four-bar linkage loads as a closed chain with one tree and one loop", "[sdf][four_bar]")
{
    const meios::expected<meios::load_result, meios::load_error> loaded = meios::load_sdf(file);
    INFO((loaded ? "" : loaded.error().message));
    REQUIRE(loaded.has_value());
    CHECK(loaded->diagnostics.empty());
    CHECK(loaded->claims == meios::all_claims);
    const meios::model<double> &robot = loaded->robot;
    CHECK(robot.kind == meios::structure::closed_chain);
    REQUIRE(robot.loops.size() == 1);
    CHECK(robot.loops.front().joint == "coupler_rocker");
    CHECK(robot.floating_roots.empty());
    REQUIRE(robot.topo.roots.size() == 1);
    CHECK(robot.links.at(static_cast<std::size_t>(robot.topo.roots.front())).name == "world");
    CHECK(robot.topo.parent_of == std::vector<int>{4, 0, 1, 0, -1});
}

TEST_CASE("a recorder of a closed chain holds a four-bar linkage, from the parser and from a replay", "[sdf][four_bar]")
{
    const meios::expected<meios::load_result, meios::load_error> loaded = meios::load_sdf(file);
    REQUIRE(loaded.has_value());
    std::ifstream in(file, std::ios::binary);
    meios::log_sink silent;
    chain_recorder parsed(silent, meios::topology_policy::fail);
    chain_recorder replayed(silent, meios::topology_policy::fail);
    sdf_session(sdf_setup{}).parse(std::string(std::istreambuf_iterator<char>(in), {}), parsed);
    CHECK(meios::replay_model(loaded->robot, replayed, silent));
    for(const meios::closed_chain<double> &chain : {parsed.result(), replayed.result()})
    {
        CHECK(names_of(chain.base.joints) == names{"world_ground_weld", "world_driver", "world_rocker", "driver_coupler", "coupler_rocker"});
        CHECK(chain.base.joints.back().closes_loop);
        CHECK(chain.base.parent_of == loaded->robot.topo.parent_of);
        REQUIRE(chain.loops.size() == 1);
        CHECK((chain.loops.front().joint == "coupler_rocker" && chain.loops.front().kind == meios::loop_kind::hinge));
    }
}

TEST_CASE("a recorder of a closed chain holds a model without loops as a recorder of a tree does", "[sdf][four_bar]")
{
    meios::expected<meios::load_result, meios::load_error> loaded = meios::load_sdf(file);
    REQUIRE(loaded.has_value());
    loaded->robot.joints.pop_back();
    loaded->robot.loops.clear();
    loaded->robot.materials.emplace_back().name = "paint";
    meios::log_sink silent;
    chain_recorder chain(silent, meios::topology_policy::fail);
    meios::pod_recorder<meios::tree<double>> tree(silent, meios::topology_policy::fail);
    CHECK((meios::replay_model(loaded->robot, chain, silent) && meios::replay_model(loaded->robot, tree, silent)));
    CHECK(chain.result().loops.empty());
    const meios::tree<double> &base = chain.result().base;
    CHECK(base.name == tree.result().name);
    CHECK(names_of(base.links) == names_of(tree.result().links));
    CHECK(names_of(base.joints) == names_of(tree.result().joints));
    CHECK(names_of(base.materials) == names{"paint"});
    CHECK(base.parent_of == tree.result().parent_of);
}
