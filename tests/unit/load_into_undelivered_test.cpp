#include <meios/io.h>
#include <meios/urdf.h>
#include <meios/model.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <algorithm>
#include <filesystem>
#include <functional>

namespace
{

using staged_load = meios::expected<meios::load_result, meios::load_error>;

const std::string undelivered_frame = "info undelivered_data: 1 frame not delivered: the sink has no on_frame";

struct journal
{
    std::vector<std::string> records;

    void operator()(meios::level lvl, const std::string &message) { (*this)(lvl, meios::diagnostic_code::unspecified, meios::source_location{}, message); }

    void operator()(meios::level lvl, const meios::source_location &at, const std::string &message) { (*this)(lvl, meios::diagnostic_code::unspecified, at, message); }

    void operator()(meios::level lvl, meios::diagnostic_code code, const meios::source_location &, const std::string &message)
    {
        records.push_back(std::string(meios::to_string(lvl)) + ' ' + std::string(meios::to_string(code)) + ": " + message);
    }
};

struct five_member_sink
{
    std::vector<std::string> events;

    void on_robot(const meios::robot_info &) { events.emplace_back("robot"); }
    void on_material(const meios::material<double> &item) { events.push_back("material " + item.name); }
    void on_link(const meios::link<double> &item) { events.push_back("link " + item.name); }
    void on_joint(const meios::joint<double> &item) { events.push_back("joint " + item.name); }
    void finish() { events.emplace_back("finish"); }
};

meios::load_result arm_with_tool()
{
    meios::load_result loaded{};
    loaded.robot.links.emplace_back().name = "base";
    loaded.robot.links.emplace_back().name = "forearm";
    meios::joint<double> &shoulder = loaded.robot.joints.emplace_back();
    shoulder.name = "shoulder";
    shoulder.parent = "base";
    shoulder.child = "forearm";
    loaded.robot.frames.emplace_back().name = "tool";
    loaded.diagnostics.emplace_back().message = "earlier";
    loaded.claims = meios::completeness::parsed | meios::completeness::topology_valid;
    return loaded;
}

bool reports_undelivered(const std::vector<meios::captured_diagnostic> &records)
{
    return std::ranges::any_of(records, [](const meios::captured_diagnostic &record) { return record.code == meios::diagnostic_code::undelivered_data; });
}

std::filesystem::path fixture(const std::string &name)
{
    return std::filesystem::path{ MEIOS_URDF_FIXTURE_DIR } / name;
}

}

TEST_CASE("a staged frame a five-member sink cannot take reaches the caller's log and the summary", "[urdf][load_urdf_into]")
{
    journal recorded;
    meios::log_sink_f log{ std::ref(recorded) };
    five_member_sink sink;
    const meios::load_summary summary = meios::detail::emit_on_success(staged_load{ arm_with_tool() }, sink, log);

    CHECK(sink.events == std::vector<std::string>{ "robot", "link base", "link forearm", "joint shoulder", "finish" });
    CHECK(recorded.records == std::vector<std::string>{ undelivered_frame });
    REQUIRE(summary.diagnostics.size() == 2);
    CHECK(summary.diagnostics.front().message == "earlier");
    CHECK(summary.diagnostics.back().code == meios::diagnostic_code::undelivered_data);
    CHECK(summary.diagnostics.back().message == "1 frame not delivered: the sink has no on_frame");
    CHECK(summary.claims == arm_with_tool().claims);
}

TEST_CASE("a log that keeps nothing still leaves the undelivered record in the summary", "[urdf][load_urdf_into]")
{
    meios::log_sink silent;
    five_member_sink sink;
    const meios::load_summary summary = meios::detail::emit_on_success(staged_load{ arm_with_tool() }, sink, silent);

    REQUIRE_FALSE(summary.diagnostics.empty());
    CHECK(summary.diagnostics.back().code == meios::diagnostic_code::undelivered_data);
    CHECK(summary.claims == arm_with_tool().claims);
}

TEST_CASE("a world_recorder keeps the staged frame and nothing is reported undelivered", "[urdf][load_urdf_into]")
{
    journal recorded;
    meios::log_sink_f log{ std::ref(recorded) };
    meios::world_recorder sink(log, meios::topology_policy::fail);
    const meios::load_summary summary = meios::detail::emit_on_success(staged_load{ arm_with_tool() }, sink, log);

    REQUIRE(sink.result().frames.size() == 1);
    CHECK(sink.result().frames.front().name == "tool");
    CHECK(std::ranges::none_of(recorded.records, [](const std::string &record) { return record.find("undelivered_data") != std::string::npos; }));
    CHECK_FALSE(reports_undelivered(summary.diagnostics));
}

TEST_CASE("a URDF loaded through either logging overload reports nothing undelivered", "[urdf][load_urdf_into]")
{
    const std::filesystem::path document = fixture("branched_all_joints.urdf");
    meios::log_sink silent;
    five_member_sink plain;
    const meios::load_summary direct = meios::load_urdf_into(document, meios::urdf_load_options{}, plain, silent);
    CHECK(plain.events.back() == "finish");
    CHECK_FALSE(reports_undelivered(direct.diagnostics));

    meios::capturing_log_sink capture{ silent };
    meios::source_stack sources;
    sources.push_back(meios::source_handle(meios::directory_source(std::filesystem::path{ MEIOS_URDF_FIXTURE_DIR }, capture)));
    five_member_sink stacked;
    const meios::load_summary layered = meios::load_urdf_into(document, meios::urdf_load_options{}, sources, stacked, capture);
    CHECK(stacked.events == plain.events);
    CHECK_FALSE(reports_undelivered(layered.diagnostics));
    CHECK_FALSE(reports_undelivered(capture.records()));
}

TEST_CASE("a URDF whose blocks the sink cannot take delivers its links and reports the blocks once", "[urdf][load_urdf_into]")
{
    journal recorded;
    meios::log_sink_f log{ std::ref(recorded) };
    five_member_sink sink;
    const meios::load_summary summary = meios::load_urdf_into(fixture("robot_control_child.urdf"), meios::urdf_load_options{}, sink, log);

    CHECK(sink.events == std::vector<std::string>{ "robot", "link base_link", "finish" });
    CHECK(recorded.records == std::vector<std::string>{ "info undelivered_data: 3 extensions not delivered: the sink has no on_extension" });
    CHECK(reports_undelivered(summary.diagnostics));
    CHECK(meios::has(summary.claims, meios::completeness::parsed));
}

TEST_CASE("a failed load touches no sink and reports nothing undelivered", "[urdf][load_urdf_into]")
{
    journal recorded;
    meios::log_sink_f log{ std::ref(recorded) };
    five_member_sink sink;
    const meios::load_summary summary = meios::load_urdf_into(fixture("cycle.urdf"), meios::urdf_load_options{}, sink, log);

    CHECK(sink.events.empty());
    CHECK(summary.claims == meios::completeness::none);
    CHECK(std::ranges::none_of(recorded.records, [](const std::string &record) { return record.find("undelivered_data") != std::string::npos; }));
    CHECK_FALSE(reports_undelivered(summary.diagnostics));
}
