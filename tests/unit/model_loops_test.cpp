#include "loop_sinks.h"

#include <meios/model.h>

#include <catch2/catch_template_test_macros.hpp>
#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstdint>

namespace
{

meios::joint<double> joining(const std::string &name, const std::string &parent, const std::string &child, std::int32_t line, bool closes)
{
    meios::joint<double> edge{};
    edge.name        = name;
    edge.parent      = parent;
    edge.child       = child;
    edge.closes_loop = closes;
    edge.origin_loc  = meios::source_location{"rig.sdf", line, 0};
    return edge;
}

// A chain from a to b to c, which the joint `ac` closes. That joint is stored first, so the order of the joints has to change.
meios::model<double> linkage()
{
    meios::model<double> robot{};
    robot.name = "rig";
    for(const std::string name : {"a", "b", "c"})
        robot.links.emplace_back().name = name;
    robot.joints = {joining("ac", "a", "c", 7, true), joining("ab", "a", "b", 5, false), joining("bc", "b", "c", 6, false)};
    robot.loops.push_back({.parent = "a", .child = "c", .joint = "ac", .kind = meios::loop_kind::hinge, .axis = {}, .parent_offset = {}, .child_offset = {}});
    return robot;
}

meios::model<double> opened()
{
    meios::model<double> robot = linkage();
    robot.joints.erase(robot.joints.begin());
    robot.loops.clear();
    return robot;
}

meios::tree<double> tree_of(const meios::model<double> &robot)
{
    meios::tree<double> out{};
    out.name   = robot.name;
    out.links  = robot.links;
    out.joints = robot.joints;
    return out;
}

template<typename Sink>
void check_refused(const meios::model<double> &robot, const std::string &record)
{
    CHECK(replay_modeled<Sink>(robot) == outcome{false, {record}});
    CHECK(replay_logged<Sink>(robot) == outcome{false, {record}});
    CHECK(replay_silent<Sink>(robot) == outcome{false, {}});
}

const notes tree_calls{"robot rig", "link a", "link b", "link c", "joint ab", "joint bc", "finish"};
const notes closed_calls{"robot rig", "link a", "link b", "link c", "joint ab", "joint bc", "closing joint ac"};


}

TEMPLATE_TEST_CASE("a replay of a model with a loop refuses a sink without on_loop before its first call", "[model][loop]", plain_sink, misspelled_sink)
{
    check_refused<TestType>(linkage(), refusal("1 loop", "rig.sdf:7"));
}

TEMPLATE_TEST_CASE("either half of a loop is enough to refuse a model", "[model][loop]", plain_sink, misspelled_sink)
{
    meios::model<double> marked = linkage();
    marked.loops.clear();
    check_refused<TestType>(marked, refusal("1 loop", "rig.sdf:7"));

    meios::model<double> constrained       = linkage();
    constrained.joints.front().closes_loop = false;
    check_refused<TestType>(constrained, refusal("1 loop"));
}

TEST_CASE("a refusal counts the constraints, or the closing joints if there is no constraint, and stands at the first closing joint", "[model][loop]")
{
    meios::model<double> robot = linkage();
    robot.joints.push_back(joining("ca", "c", "a", 9, true));
    check_refused<plain_sink>(robot, refusal("1 loop", "rig.sdf:7"));
    robot.loops.clear();
    check_refused<plain_sink>(robot, refusal("2 loops", "rig.sdf:7"));
    robot.joints.front().origin_loc.reset();
    check_refused<plain_sink>(robot, refusal("2 loops"));
}

TEST_CASE("a replay hands a model with a loop to a sink that has on_loop", "[model][loop]")
{
    const notes calls = ended_by(closed_calls, {"loop ac", "finish"});
    CHECK(replay_modeled<loop_sink>(linkage()) == outcome{true, calls});
    CHECK(replay_logged<loop_sink>(linkage()) == outcome{true, calls});
    CHECK(replay_silent<loop_sink>(linkage()) == outcome{true, calls});
}

TEMPLATE_TEST_CASE("a replay of a tree refuses a closing joint to a sink without on_loop", "[model][loop]", plain_sink, misspelled_sink)
{
    const meios::tree<double> robot = tree_of(linkage());
    CHECK(replay_logged<TestType>(robot) == outcome{false, {refusal("1 loop", "rig.sdf:7")}});
    CHECK(replay_silent<TestType>(robot) == outcome{false, {}});
}

TEST_CASE("a replay of a tree hands its closing joint last to a sink that has on_loop", "[model][loop]")
{
    const outcome expected{true, ended_by(closed_calls, {"finish"})};
    CHECK(replay_logged<loop_sink>(tree_of(linkage())) == expected);
    CHECK(replay_silent<loop_sink>(tree_of(linkage())) == expected);
}

TEMPLATE_TEST_CASE("a robot without a loop reaches every sink", "[model][loop]", plain_sink, misspelled_sink, loop_sink)
{
    CHECK(replay_modeled<TestType>(opened()) == outcome{true, tree_calls});
    CHECK(replay_logged<TestType>(opened()) == outcome{true, tree_calls});
    CHECK(replay_silent<TestType>(opened()) == outcome{true, tree_calls});
    CHECK(replay_logged<TestType>(tree_of(opened())) == outcome{true, tree_calls});
    CHECK(replay_silent<TestType>(tree_of(opened())) == outcome{true, tree_calls});
}

TEST_CASE("an adapter driven by hand reports the loops it could not hand on as an error before finish", "[model][loop]")
{
    notes told;
    told_log log(told);
    plain_sink plain{told};
    meios::sink_adapter<plain_sink> adapter(plain, log);
    CHECK_FALSE(adapter.accepts_loops());
    adapter.on_frame({});
    adapter.on_loop({});
    adapter.finish();
    CHECK(told ==
          notes{"info undelivered_data: 1 frame not delivered: the sink has no on_frame", "error undelivered_data: 1 loop constraint not delivered: the sink has no on_loop", "finish"});

    loop_sink taking{{told}};
    CHECK(meios::sink_adapter<loop_sink>(taking, log).accepts_loops());
}

TEST_CASE("a replay into an adapter asks the sink behind it, through a second adapter too", "[model][loop]")
{
    notes told;
    told_log log(told);
    plain_sink plain{told};
    meios::sink_adapter<plain_sink> inner(plain, log);
    meios::sink_adapter<meios::sink_adapter<plain_sink>> outer(inner, log);
    CHECK_FALSE(outer.accepts_loops());
    CHECK_FALSE(meios::replay_model(linkage(), inner, log));
    CHECK_FALSE(meios::replay(tree_of(linkage()), outer, log));
    CHECK_FALSE(meios::replay(linkage(), static_cast<meios::erased_sink &>(outer)));
    CHECK(told == notes(2, refusal("1 loop", "rig.sdf:7")));

    told.clear();
    loop_sink taking{{told}};
    meios::sink_adapter<loop_sink> open(taking, log);
    CHECK(meios::replay_model(linkage(), open, log));
    CHECK(told == ended_by(closed_calls, {"loop ac", "finish"}));
}

TEST_CASE("the base of a recorded closed chain reaches no sink without on_loop", "[model][loop]")
{
    meios::log_sink silent;
    meios::pod_recorder<meios::closed_chain<double>> recorder(silent, meios::topology_policy::fail);
    REQUIRE(meios::replay_model(linkage(), recorder, silent));
    CHECK(recorder.result().loops.size() == 1);
    CHECK(recorder.result().base.parent_of == std::vector<int>{-1, 0, 1});
    CHECK(replay_logged<plain_sink>(recorder.result().base) == outcome{false, {refusal("1 loop", "rig.sdf:7")}});
    CHECK(replay_logged<loop_sink>(recorder.result().base) == outcome{true, ended_by(closed_calls, {"finish"})});
}
