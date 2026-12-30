#include <meios/model.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <functional>

namespace
{

struct journal
{
    std::vector<std::string> &events;
    std::vector<std::string> records;

    void operator()(meios::level lvl, const std::string &message) { (*this)(lvl, meios::diagnostic_code::unspecified, meios::source_location{}, message); }

    void operator()(meios::level lvl, const meios::source_location &at, const std::string &message) { (*this)(lvl, meios::diagnostic_code::unspecified, at, message); }

    void operator()(meios::level lvl, meios::diagnostic_code code, const meios::source_location &, const std::string &message)
    {
        events.emplace_back("log");
        records.push_back(std::string(meios::to_string(lvl)) + ' ' + std::string(meios::to_string(code)) + ": " + message);
    }
};

struct five_member_sink
{
    std::vector<std::string> &events;

    void on_robot(const meios::robot_info &) { events.emplace_back("robot"); }
    void on_material(const meios::material<double> &item) { events.push_back("material " + item.name); }
    void on_link(const meios::link<double> &item) { events.push_back("link " + item.name); }
    void on_joint(const meios::joint<double> &item) { events.push_back("joint " + item.name); }
    void finish() { events.emplace_back("finish"); }
};

struct loop_only_sink : five_member_sink
{
    void on_loop(const meios::loop_constraint<double> &item) { events.push_back("loop " + item.joint); }
};

struct full_sink : loop_only_sink
{
    void on_frame(const meios::frame<double> &item) { events.push_back("frame " + item.name); }
    void on_extension(const meios::extension &item) { events.push_back("extension " + item.local); }
    void on_floating_root(const meios::floating_root<double> &item) { events.push_back("floating_root " + item.link); }
};

template <typename Sink>
journal drive(const meios::model<double> &robot, Sink &sink, std::vector<std::string> &events)
{
    journal recorded{ events, {} };
    meios::log_sink_f log{ std::ref(recorded) };
    meios::replay_model(robot, sink, log);
    return recorded;
}

meios::model<double> arm_with_tool()
{
    meios::model<double> robot{};
    robot.links.emplace_back().name = "base";
    robot.links.emplace_back().name = "forearm";
    meios::joint<double> &shoulder = robot.joints.emplace_back();
    shoulder.name = "shoulder";
    shoulder.parent = "base";
    shoulder.child = "forearm";
    robot.frames.emplace_back().name = "tool";
    return robot;
}

meios::model<double> every_stream(std::size_t copies)
{
    meios::model<double> robot{};
    robot.name = "rig";
    for(std::size_t i = 0; i < copies; ++i)
    {
        const std::string tag = std::to_string(i);
        robot.materials.emplace_back().name = "paint" + tag;
        robot.links.emplace_back().name = "link" + tag;
        robot.joints.push_back({ .name = "joint" + tag, .parent = "link" + tag, .child = "link" + std::to_string((i + 1) % copies), .closes_loop = i + 1 == copies });
        robot.frames.emplace_back().name = "frame" + tag;
        robot.extensions.emplace_back().local = "ext" + tag;
        robot.floating_roots.emplace_back().link = "root" + tag;
        robot.loops.emplace_back().joint = "loop" + tag;
    }
    return robot;
}

template <typename Item>
std::vector<std::string> names(const std::vector<Item> &items, std::string Item::*member)
{
    std::vector<std::string> out;
    for(const Item &item : items)
        out.push_back(item.*member);
    return out;
}

}

TEST_CASE("a replay into a five-member sink reports the frame it cannot take before finish", "[model][sink]")
{
    std::vector<std::string> events;
    five_member_sink sink{ events };
    const journal recorded = drive(arm_with_tool(), sink, events);
    CHECK(events == std::vector<std::string>{ "robot", "link base", "link forearm", "joint shoulder", "log", "finish" });
    CHECK(recorded.records == std::vector<std::string>{ "info undelivered_data: 1 frame not delivered: the sink has no on_frame" });
}

TEST_CASE("a replay into a world_recorder keeps the frame and reports nothing", "[model][sink]")
{
    std::vector<std::string> events;
    journal recorded{ events, {} };
    meios::log_sink_f log{ std::ref(recorded) };
    meios::world_recorder recorder(log, meios::topology_policy::fail);
    meios::replay_model(arm_with_tool(), recorder, log);
    CHECK(recorder.ok());
    CHECK(names(recorder.result().frames, &meios::frame<double>::name) == std::vector<std::string>{ "tool" });
    CHECK(recorded.records.empty());
}

TEST_CASE("an empty model replays as robot then finish", "[model][sink]")
{
    std::vector<std::string> events;
    full_sink sink{ { { events } } };
    const journal recorded = drive(meios::model<double>{}, sink, events);
    CHECK(events == std::vector<std::string>{ "robot", "finish" });
    CHECK(recorded.records.empty());
}

TEST_CASE("a replay sends tree joints before closing joints and keeps the stored order of each", "[model][sink]")
{
    meios::model<double> robot = every_stream(1);
    robot.joints.clear();
    for(const std::string name : { "c0", "t0", "c1", "t1" })
    {
        meios::joint<double> &edge = robot.joints.emplace_back();
        edge.name = name;
        edge.closes_loop = name[0] == 'c';
    }
    std::vector<std::string> events;
    full_sink sink{ { { events } } };
    CHECK(drive(robot, sink, events).records.empty());
    CHECK(events == std::vector<std::string>{ "robot", "material paint0", "link link0", "joint t0", "joint t1", "joint c0", "joint c1", "frame frame0",
                                              "extension ext0", "floating_root root0", "loop loop0", "finish" });
}

TEST_CASE("a replay delivers two identical frames as two", "[model][sink]")
{
    meios::model<double> robot{};
    robot.frames.emplace_back().name = "tool";
    robot.frames.emplace_back().name = "tool";
    std::vector<std::string> events;
    full_sink sink{ { { events } } };
    drive(robot, sink, events);
    CHECK(events == std::vector<std::string>{ "robot", "frame tool", "frame tool", "finish" });
}

TEST_CASE("a sink taking only loops receives them and gets a record for each other stream", "[model][sink]")
{
    std::vector<std::string> events;
    loop_only_sink sink{ { events } };
    const journal recorded = drive(every_stream(1), sink, events);
    CHECK(events == std::vector<std::string>{ "robot", "material paint0", "link link0", "joint joint0", "loop loop0", "log", "log", "log", "finish" });
    CHECK(recorded.records == std::vector<std::string>{ "info undelivered_data: 1 frame not delivered: the sink has no on_frame",
                                                        "info undelivered_data: 1 extension not delivered: the sink has no on_extension",
                                                        "info undelivered_data: 1 floating root not delivered: the sink has no on_floating_root" });
}

TEST_CASE("every datum survives a replay or is counted in its stream's record", "[model][sink]")
{
    const meios::model<double> robot = every_stream(2);
    meios::log_sink quiet;
    meios::world_recorder recorder(quiet, meios::topology_policy::fail);
    meios::replay_model(robot, recorder, quiet);
    CHECK(recorder.ok());
    const meios::model<double> &back = recorder.result();
    CHECK(back.name == robot.name);
    CHECK(names(back.materials, &meios::material<double>::name) == names(robot.materials, &meios::material<double>::name));
    CHECK(names(back.links, &meios::link<double>::name) == names(robot.links, &meios::link<double>::name));
    CHECK(names(back.joints, &meios::joint<double>::name) == names(robot.joints, &meios::joint<double>::name));
    CHECK(names(back.frames, &meios::frame<double>::name) == names(robot.frames, &meios::frame<double>::name));
    CHECK(names(back.extensions, &meios::extension::local) == names(robot.extensions, &meios::extension::local));
    CHECK(names(back.floating_roots, &meios::floating_root<double>::link) == names(robot.floating_roots, &meios::floating_root<double>::link));
    CHECK(names(back.loops, &meios::loop_constraint<double>::joint) == names(robot.loops, &meios::loop_constraint<double>::joint));
    std::vector<std::string> events;
    five_member_sink sink{ events };
    const journal recorded = drive(robot, sink, events);
    CHECK(events == std::vector<std::string>{ "robot", "material paint0", "material paint1", "link link0", "link link1", "joint joint0", "joint joint1",
                                              "log", "log", "log", "log", "finish" });
    CHECK(recorded.records == std::vector<std::string>{ "info undelivered_data: 2 frames not delivered: the sink has no on_frame",
                                                        "info undelivered_data: 2 extensions not delivered: the sink has no on_extension",
                                                        "warn undelivered_data: 2 floating roots not delivered: the sink has no on_floating_root, so their places in the world are lost",
                                                        "info undelivered_data: 2 loop constraints not delivered: the sink has no on_loop" });
}
