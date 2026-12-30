#include <meios/model.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstdint>
#include <functional>

namespace
{

struct journal
{
    struct record
    {
        meios::level lvl;
        meios::diagnostic_code code;
        std::string message;
    };

    std::vector<std::string> &events;
    std::vector<record> records;

    void operator()(meios::level lvl, const std::string &message)
    {
        (*this)(lvl, meios::diagnostic_code::unspecified, meios::source_location{}, message);
    }

    void operator()(meios::level lvl, const meios::source_location &at, const std::string &message)
    {
        (*this)(lvl, meios::diagnostic_code::unspecified, at, message);
    }

    void operator()(meios::level lvl, meios::diagnostic_code code, const meios::source_location &, const std::string &message)
    {
        events.emplace_back("log");
        records.push_back({ lvl, code, message });
    }
};

struct five_member_sink
{
    std::vector<std::string> &events;

    void on_robot(const meios::robot_info &) { events.emplace_back("robot"); }
    void on_material(const meios::material<double> &) { events.emplace_back("material"); }
    void on_link(const meios::link<double> &) { events.emplace_back("link"); }
    void on_joint(const meios::joint<double> &) { events.emplace_back("joint"); }
    void finish() { events.emplace_back("finish"); }
};

struct full_sink : five_member_sink
{
    void on_frame(const meios::frame<double> &item) { events.push_back("frame " + item.name); }
    void on_extension(const meios::extension &item) { events.push_back("extension " + item.local); }
    void on_floating_root(const meios::floating_root<double> &item) { events.push_back("floating_root " + item.link); }
    void on_loop(const meios::loop_constraint<double> &item) { events.push_back("loop " + item.joint); }
};

struct misspelled_sink : five_member_sink
{
    void on_loops(const meios::loop_constraint<double> &) { events.emplace_back("loops"); }
};

struct stream_counts
{
    std::int32_t frames;
    std::int32_t extensions;
    std::int32_t floating_roots;
    std::int32_t loops;
};

void feed_streams(meios::erased_sink &adapter, const stream_counts &counts)
{
    meios::frame<double> mount{};
    meios::extension ext{};
    ext.local = "drive";
    meios::floating_root<double> root{};
    root.link = "chassis";
    meios::loop_constraint<double> closure{};
    closure.joint = "pin";
    for(std::int32_t i = 0; i < counts.frames; ++i)
    {
        mount.name = "mount" + std::to_string(i);
        adapter.on_frame(mount);
    }
    for(std::int32_t i = 0; i < counts.extensions; ++i)
        adapter.on_extension(ext);
    for(std::int32_t i = 0; i < counts.floating_roots; ++i)
        adapter.on_floating_root(root);
    for(std::int32_t i = 0; i < counts.loops; ++i)
        adapter.on_loop(closure);
}

void feed(meios::erased_sink &adapter, const stream_counts &counts)
{
    adapter.on_robot(meios::robot_info{});
    adapter.on_material(meios::material<double>{});
    adapter.on_link(meios::link<double>{});
    adapter.on_joint(meios::joint<double>{});
    feed_streams(adapter, counts);
    adapter.finish();
}

template <typename Sink>
journal drive(Sink &sink, std::vector<std::string> &events, const stream_counts &counts)
{
    journal recorded{ events, {} };
    meios::log_sink_f log{ std::ref(recorded) };
    meios::sink_adapter<Sink> adapter{ sink, log };
    feed(adapter, counts);
    return recorded;
}

meios::model<double> record(const stream_counts &counts)
{
    meios::log_sink log;
    meios::world_recorder recorder(log, meios::topology_policy::fail);
    meios::sink_adapter<meios::world_recorder> adapter{ recorder, log };
    feed(adapter, counts);
    return recorder.take_model();
}

const std::vector<std::string> five_member_events{ "robot", "material", "link", "joint" };

}

static_assert(meios::takes_frames<meios::world_recorder> && meios::takes_extensions<meios::world_recorder>);
static_assert(meios::takes_floating_roots<meios::world_recorder> && meios::takes_loops<meios::world_recorder>);

TEST_CASE("an adapter counts each stream a five-member sink lacks and reports it before finish", "[model][sink]")
{
    std::vector<std::string> events;
    five_member_sink sink{ events };
    const journal recorded = drive(sink, events, { 2, 1, 0, 3 });
    std::vector<std::string> expected = five_member_events;
    expected.insert(expected.end(), { "log", "log", "log", "finish" });
    CHECK(events == expected);
    REQUIRE(recorded.records.size() == 3);
    for(const journal::record &item : recorded.records)
        CHECK(item.code == meios::diagnostic_code::undelivered_data);
    CHECK(recorded.records[0].lvl == meios::level::info);
    CHECK(recorded.records[1].lvl == meios::level::info);
    CHECK(recorded.records[2].lvl == meios::level::error);
    CHECK(recorded.records[0].message == "2 frames not delivered: the sink has no on_frame");
    CHECK(recorded.records[1].message == "1 extension not delivered: the sink has no on_extension");
    CHECK(recorded.records[2].message == "3 loop constraints not delivered: the sink has no on_loop");
}

TEST_CASE("an adapter forwards every stream a full sink takes and reports nothing", "[model][sink]")
{
    std::vector<std::string> events;
    full_sink sink{ { events } };
    const journal recorded = drive(sink, events, { 2, 1, 1, 3 });
    std::vector<std::string> expected = five_member_events;
    expected.insert(expected.end(), { "frame mount0", "frame mount1", "extension drive", "floating_root chassis" });
    expected.insert(expected.end(), { "loop pin", "loop pin", "loop pin", "finish" });
    CHECK(events == expected);
    CHECK(recorded.records.empty());
}

TEST_CASE("an adapter handed none of the optional streams reports nothing", "[model][sink]")
{
    std::vector<std::string> events;
    five_member_sink sink{ events };
    const journal recorded = drive(sink, events, { 0, 0, 0, 0 });
    std::vector<std::string> expected = five_member_events;
    expected.emplace_back("finish");
    CHECK(events == expected);
    CHECK(recorded.records.empty());
}

TEST_CASE("an adapter counts a loop handed to a sink whose callback is misspelled", "[model][sink]")
{
    std::vector<std::string> events;
    misspelled_sink sink{ { events } };
    const journal recorded = drive(sink, events, { 0, 0, 0, 1 });
    REQUIRE(recorded.records.size() == 1);
    CHECK(recorded.records[0].lvl == meios::level::error);
    CHECK(recorded.records[0].code == meios::diagnostic_code::undelivered_data);
    CHECK(recorded.records[0].message == "1 loop constraint not delivered: the sink has no on_loop");
}

TEST_CASE("a world_recorder keeps every optional stream in arrival order and a loop closes the chain", "[model][sink]")
{
    const meios::model<double> robot = record({ 2, 1, 1, 1 });
    REQUIRE(robot.frames.size() == 2);
    CHECK(robot.frames[0].name == "mount0");
    CHECK(robot.frames[1].name == "mount1");
    REQUIRE(robot.extensions.size() == 1);
    CHECK(robot.extensions[0].local == "drive");
    REQUIRE(robot.floating_roots.size() == 1);
    CHECK(robot.floating_roots[0].link == "chassis");
    REQUIRE(robot.loops.size() == 1);
    CHECK(robot.loops[0].joint == "pin");
    CHECK(robot.kind == meios::structure::closed_chain);
    CHECK(record({ 2, 1, 1, 0 }).kind == meios::structure::tree);
}
