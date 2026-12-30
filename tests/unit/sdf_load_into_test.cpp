#include "record_leaves.h"
#include "sdf_load_fixture.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <algorithm>
#include <filesystem>

using meios::level;
using meios::completeness;
using meios::diagnostic_code;

namespace
{

// The joint and the frame are written before the links.
const std::string assorted = in_model("<joint name=\"shoulder\" type=\"ball\"><parent>base</parent><child>upper</child></joint>"
                                      "<frame name=\"tool\" attached_to=\"upper\"/><sim:motor/>"
                                      "<link name=\"base\"/><link name=\"upper\"/><link name=\"cup\"><pose>0.1 0.2 0.3 0 0 0</pose></link>");

struct grade_log final : public meios::log_sink
{
    using meios::log_sink::log;

    void log(level lvl, diagnostic_code code, const meios::source_location &, const std::string &) override
    {
        if(code == diagnostic_code::undelivered_data)
            undelivered.push_back(lvl);
    }

    std::vector<level> undelivered;
};

struct tree_sink
{
    std::size_t links;
    bool finished;

    void on_robot(const meios::robot_info &)
    {
    }

    void on_material(const meios::material<double> &)
    {
    }

    void on_link(const meios::link<double> &)
    {
        ++links;
    }

    void on_joint(const meios::joint<double> &)
    {
    }

    void on_frame(const meios::frame<double> &)
    {
    }

    void finish()
    {
        finished = true;
    }
};

std::size_t undelivered_in(const meios::load_summary &summary)
{
    return static_cast<std::size_t>(std::ranges::count(summary.diagnostics, diagnostic_code::undelivered_data, &meios::captured_diagnostic::code));
}

void check_nothing_delivered(const std::filesystem::path &file, diagnostic_code code, const meios::sdf_load_options &opts = {})
{
    INFO(file);
    noting_sink sink;
    const meios::load_summary summary = meios::load_sdf_into(file, opts, sink);
    CHECK(sink.calls.empty());
    CHECK(summary.claims == completeness::none);
    CHECK(std::ranges::count(summary.diagnostics, code, &meios::captured_diagnostic::code) == 1);
}

std::vector<std::string> texts_of(const meios::model<double> &robot)
{
    std::vector<std::string> out;
    for(const record_leaves::leaf &one : record_leaves::leaves_of(robot))
        out.push_back(one.at + " = " + one.text);
    return out;
}

}

TEST_CASE("a sink gets the calls of a load in the order the parser makes them", "[sdf][load_sdf_into]")
{
    const include_tree::tree held;
    noting_sink loaded;
    const meios::load_summary summary = meios::load_sdf_into(written(held, assorted), meios::sdf_load_options{}, loaded);
    CHECK(summary.claims == meios::all_claims);
    CHECK(summary.diagnostics.empty());

    noting_sink parsed;
    sdf_session(sdf_setup{}).parse(assorted, parsed);
    CHECK(loaded.calls == parsed.calls);
    CHECK(loaded.calls ==
          std::vector<std::string>{"robot arm", "link base", "link upper", "link cup", "joint shoulder", "frame __model__", "frame base", "frame upper", "frame cup", "frame shoulder",
                                   "frame tool", "extension motor", "floating root base", "floating root cup", "finish"});
}

TEST_CASE("a sink of records holds what load_sdf returns", "[sdf][load_sdf_into]")
{
    const include_tree::tree held;
    const std::filesystem::path file = written(held, assorted);
    meios::log_sink silent;
    meios::world_recorder recorder(silent, meios::topology_policy::skip);
    const meios::load_summary summary = meios::load_sdf_into(file, meios::sdf_load_options{}, recorder, silent);
    const load_outcome loaded         = meios::load_sdf(file);
    REQUIRE(loaded.has_value());
    CHECK(summary.claims == loaded->claims);
    CHECK(texts_of(recorder.take_model()) == texts_of(loaded->robot));
}

TEST_CASE("a refused load makes no call to the sink and claims nothing", "[sdf][load_sdf_into]")
{
    const include_tree::tree held;
    for(const refused_text &one : texts_without_a_robot())
        check_nothing_delivered(written(held, one.text), one.code);
    for(const std::filesystem::path &path : unreadable_paths(held))
        check_nothing_delivered(path, diagnostic_code::cannot_open);
    check_nothing_delivered(written(held, in_model("<link name=\"base\"/><plugin name=\"drive\" filename=\"libdrive.so\"/>")), diagnostic_code::plugin_refused);
    check_nothing_delivered(written(held, in_model("<link name=\"base\"/>") + "trailing"), diagnostic_code::trailing_content);
}

TEST_CASE("a mesh that is not found keeps the model from the sink, which the parser alone would reach", "[sdf][load_sdf_into]")
{
    const include_tree::tree held;
    const std::string text = in_link("<visual name=\"shell\"><geometry><mesh><uri>absent.stl</uri></mesh></geometry></visual>");
    sdf_setup setup;
    setup.on_missing = meios::missing_asset::fail;
    CHECK(read_sdf(text, setup).sink.links.size() == 1);

    check_nothing_delivered(written(held, text), diagnostic_code::unresolved_asset);
}

TEST_CASE("a sink without the callback for floating roots is told once that a place is lost", "[sdf][load_sdf_into]")
{
    const include_tree::tree held;
    grade_log log;
    tree_sink sink{};
    const meios::load_summary summary = meios::load_sdf_into(written(held, in_model("<link name=\"cup\"><pose>1 0 0 0 0 0</pose></link>")), meios::sdf_load_options{}, sink, log);
    CHECK(sink.links == 1);
    CHECK(sink.finished);
    CHECK(log.undelivered == std::vector<level>{level::warn});
    CHECK(undelivered_in(summary) == 1);
}
