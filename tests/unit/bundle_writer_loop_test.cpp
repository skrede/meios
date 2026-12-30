#include "bundle_writer_pkg_fixture.h"
#include "bundle_writer_joint_fixture.h"

#include <meios/io.h>
#include <meios/sdf.h>
#include <meios/model.h>
#include <meios/bundle.h>

#include <meios/diagnostic/capturing_log_sink.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstdint>
#include <sstream>
#include <filesystem>

static_assert(meios::takes_loops<meios::urdf_writer>);

namespace
{

const std::string bare_loop = "0: a loop joins link 'upper' to link 'lower', and URDF cannot hold one";

std::string closing(const std::string &joint, std::int32_t line)
{
    return std::to_string(line) + ": joint '" + joint + "' closes a loop, and URDF cannot hold one";
}

void add_loop(meios::model<double> &robot, const std::string &name, std::int32_t line, meios::joint_kind kind = meios::joint_kind::revolute)
{
    meios::joint<double> edge = elbow(kind);
    edge.name                 = name;
    edge.closes_loop          = true;
    edge.origin_loc           = meios::source_location{"arm.sdf", line, 3};
    robot.joints.push_back(edge);
    meios::loop_constraint<double> item{};
    item.parent = edge.parent;
    item.child  = edge.child;
    item.joint  = name;
    robot.loops.push_back(item);
}

meios::model<double> braced()
{
    meios::model<double> robot = arm_with(elbow(meios::joint_kind::revolute));
    add_loop(robot, "brace", 12);
    return robot;
}

// Without its frames, which the writer reports that it does not take, and with bounds for its joints, whose limits URDF
// could not hold either: the loop alone is left to refuse.
meios::model<double> four_bar()
{
    auto loaded = meios::load_sdf(std::filesystem::path(MEIOS_SDF_FIXTURE_DIR) / "four_bar" / "four_bar.sdf");
    REQUIRE(loaded.has_value());
    loaded->robot.frames.clear();
    for(meios::joint<double> &edge : loaded->robot.joints)
        if(edge.limits)
            edge.limits = elbow(edge.kind).limits;
    return loaded->robot;
}

meios::tree<double> tree_of(const meios::model<double> &robot)
{
    meios::tree<double> out{};
    out.name   = robot.name;
    out.links  = robot.links;
    out.joints = robot.joints;
    return out;
}

// Written `line: message`.
std::vector<std::string> refusals(const written &result)
{
    CHECK(result.status == meios::emit_status::unwritable);
    CHECK(result.text.empty());
    std::vector<std::string> out;
    for(const meios::captured_diagnostic &one : result.records)
    {
        CHECK(one.code == meios::diagnostic_code::unwritable_model);
        out.push_back(std::to_string(one.loc.line) + ": " + one.message);
    }
    return out;
}

template<typename Robot>
void check_not_bundled(const Robot &robot, const std::string &expected)
{
    const std::filesystem::path root = scratch_root("loop");
    CHECK(refusals(bundled_model(robot, root)) == std::vector<std::string>{expected});
    CHECK_FALSE(std::filesystem::exists(root));
    std::filesystem::remove_all(root);
}

}

TEST_CASE("a four-bar linkage is neither flattened nor bundled, and the error stands at the joint that closes it", "[bundle][writer][loop]")
{
    const meios::model<double> robot = four_bar();
    const meios::joint<double> &last = robot.joints.back();
    REQUIRE((last.name == "coupler_rocker" && last.origin_loc && last.origin_loc->line > 0));
    const std::string expected = closing("coupler_rocker", last.origin_loc->line);
    CHECK(refusals(flattened_model(robot)) == std::vector<std::string>{expected});
    check_not_bundled(robot, expected);

    meios::log_sink silent;
    meios::capturing_log_sink log{silent};
    meios::source_stack sources;
    std::ostringstream out;
    const meios::emit_status status = meios::flatten(robot, sources, out, log).status;
    CHECK(refusals({status, out.str(), log.records()}) == std::vector<std::string>{expected});
    CHECK(log.errors() == 1);
}

TEST_CASE("a tree with a closing joint is not bundled, and no folder is made", "[bundle][writer][loop]")
{
    check_not_bundled(tree_of(braced()), closing("brace", 12));
}

TEST_CASE("each loop is refused in the order of the model, and a ball joint that closes one for the loop alone", "[bundle][writer][loop]")
{
    meios::model<double> robot = braced();
    add_loop(robot, "pin", 9, meios::joint_kind::ball);
    CHECK(refusals(flattened_model(robot)) == std::vector<std::string>{closing("brace", 12), closing("pin", 9)});
}

TEST_CASE("a floating root beside a loop is refused as well", "[bundle][writer][loop]")
{
    meios::model<double> robot               = braced();
    robot.floating_roots.emplace_back().link = "upper";
    CHECK(refusals(flattened_model(robot)) == std::vector<std::string>{closing("brace", 12), "0: link 'upper' floats freely, and URDF cannot hold its place in the world"});
}

TEST_CASE("either half of a loop is enough to refuse a model", "[bundle][writer][loop]")
{
    meios::model<double> marked = braced();
    marked.loops.clear();
    CHECK(refusals(flattened_model(marked)) == std::vector<std::string>{closing("brace", 12)});
    check_not_bundled(marked, closing("brace", 12));

    meios::model<double> constrained = braced();
    constrained.joints.pop_back();
    CHECK(refusals(flattened_model(constrained)) == std::vector<std::string>{bare_loop});
    check_not_bundled(constrained, bare_loop);

    meios::model<double> unmarked      = braced();
    unmarked.joints.back().closes_loop = false;
    CHECK(refusals(flattened_model(unmarked)) == std::vector<std::string>{bare_loop});
}

TEST_CASE("a writer driven by hand writes nothing after a loop", "[bundle][writer][loop]")
{
    meios::log_sink silent;
    meios::capturing_log_sink log{silent};
    std::ostringstream out;
    meios::urdf_writer writer(out, log);
    writer.on_robot({"arm", {}});
    writer.on_loop(braced().loops.front());
    writer.finish();
    CHECK(refusals({writer.status().status, out.str(), log.records()}) == std::vector<std::string>{bare_loop});
}

TEST_CASE("the same model without its closing joint and its loop is written", "[bundle][writer][loop]")
{
    meios::model<double> robot = braced();
    robot.joints.pop_back();
    robot.loops.clear();
    const written result = flattened_model(robot);
    CHECK(result.status == meios::emit_status::ok);
    CHECK(result.records.empty());
    CHECK_FALSE(result.text.empty());
    CHECK(result.text == flattened(elbow(meios::joint_kind::revolute)).text);
}
