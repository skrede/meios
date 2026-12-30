#include "loop_sinks.h"
#include "sdf_joint_text.h"
#include "sdf_load_fixture.h"
#include "unpacked_layer_fixture.h"

#include <catch2/catch_template_test_macros.hpp>
#include <catch2/catch_test_macros.hpp>

#include <string>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <algorithm>
#include <filesystem>

using meios::diagnostic_code;
using unpacked_layer_fixture::shelf;

namespace
{

const std::filesystem::path four_bar = std::filesystem::path(MEIOS_SDF_FIXTURE_DIR) / "four_bar" / "four_bar.sdf";

std::string text_of(const std::filesystem::path &file)
{
    std::ifstream in(file, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}

std::string at_joint(const std::filesystem::path &file, const std::string &joint)
{
    const std::string text = text_of(file);
    const std::size_t at   = text.find("<joint name=\"" + joint + '"');
    REQUIRE(at != std::string::npos);
    return file.generic_string() + ':' + std::to_string(1 + std::count(text.begin(), text.begin() + static_cast<std::ptrdiff_t>(at), '\n'));
}

struct loaded_into
{
    notes told;
    meios::load_summary summary;
};

template<typename Sink>
loaded_into load_into(const std::filesystem::path &file)
{
    loaded_into out{};
    Sink sink{{out.told}};
    told_log log(out.told);
    out.summary = meios::load_sdf_into(file, meios::sdf_load_options{}, sink, log);
    return out;
}

template<typename Sink>
notes parsed(const std::string &text, sdf_setup setup = {})
{
    notes told;
    Sink sink{{told}};
    told_log log(told);
    setup.log = log;
    sdf_session(setup).parse(text, sink);
    return told;
}

// What ends a load into a sink that takes neither frames nor floating roots, where one link floats at the origin.
notes told_without(const std::string &frames)
{
    return {"info undelivered_data: " + frames + " not delivered: the sink has no on_frame", "info undelivered_data: 1 floating root not delivered: the sink has no on_floating_root",
            "finish"};
}

void check_refused(const std::string &text, const std::string &loops, std::int32_t line)
{
    CAPTURE(text);
    const include_tree::tree held;
    const std::filesystem::path file = written(held, text);
    CHECK(parsed<plain_sink>(text) == notes{refusal(loops, "inline.sdf:" + std::to_string(line))});
    CHECK(load_into<plain_sink>(file).told == notes{refusal(loops, file.generic_string() + ':' + std::to_string(line))});
}

}

TEMPLATE_TEST_CASE("a load of a four-bar linkage into a sink without on_loop fails with one error and no call", "[sdf][loop]", plain_sink, misspelled_sink)
{
    const std::string error  = refusal("1 loop", at_joint(four_bar, "coupler_rocker"));
    const loaded_into logged = load_into<TestType>(four_bar);
    CHECK(logged.told == notes{error});
    CHECK(logged.summary.claims == meios::completeness::none);
    REQUIRE(logged.summary.diagnostics.size() == 1);
    CHECK(logged.summary.diagnostics.front().code == diagnostic_code::undelivered_data);
    CHECK(error.ends_with(logged.summary.diagnostics.front().message));

    notes told;
    TestType sink{{told}};
    const meios::load_summary silent = meios::load_sdf_into(four_bar, meios::sdf_load_options{}, sink);
    CHECK(told.empty());
    CHECK(silent.claims == meios::completeness::none);
    CHECK(silent.diagnostics.size() == 1);
}

TEMPLATE_TEST_CASE("the parser and a replay refuse a four-bar linkage to a sink without on_loop, as a load does", "[sdf][loop]", plain_sink, misspelled_sink)
{
    const notes error{refusal("1 loop", at_joint(four_bar, "coupler_rocker"))};
    sdf_setup setup;
    setup.document = four_bar;
    CHECK(parsed<TestType>(text_of(four_bar), setup) == error);

    const load_outcome loaded = meios::load_sdf(four_bar);
    REQUIRE(whole(loaded));
    notes told;
    TestType sink{{told}};
    told_log log(told);
    CHECK_FALSE(meios::replay(loaded->robot, sink));
    CHECK(told.empty());
    CHECK_FALSE(meios::replay_model(loaded->robot, sink, log));
    CHECK(told == error);
}

TEST_CASE("a recorder of a tree stays empty where the model has a loop", "[sdf][loop]")
{
    notes told;
    told_log log(told);
    meios::pod_recorder<meios::tree<double>> loaded(log, meios::topology_policy::fail);
    CHECK(meios::load_sdf_into(four_bar, meios::sdf_load_options{}, loaded, log).claims == meios::completeness::none);
    CHECK(untouched(loaded.result()));

    meios::pod_recorder<meios::tree<double>> pushed(log, meios::topology_policy::fail);
    sdf_session(sdf_setup{}).parse(text_of(four_bar), pushed);
    CHECK(untouched(pushed.result()));
    CHECK(told.size() == 1);
}

TEST_CASE("the error counts the loops and stands at the joint that closes the first one", "[sdf][loop]")
{
    check_refused(joined("ab bc ac cd"), "1 loop", 4);
    check_refused(joined("ab bc ac cd ad"), "2 loops", 4);
    check_refused(joined("wa wb ab"), "1 loop", 4);
}

TEST_CASE("what a load said before the refusal stays in its summary, and the refusal comes last", "[sdf][loop]")
{
    const include_tree::tree held;
    const loaded_into out = load_into<plain_sink>(written(held, with_marks(joined("ab bc ac xy"), {"xy"})));
    CHECK(out.told.size() == 2);
    REQUIRE(out.summary.diagnostics.size() == 2);
    CHECK(out.summary.diagnostics.front().code == diagnostic_code::extension_ignored);
    CHECK(out.summary.diagnostics.back().code == diagnostic_code::undelivered_data);
    CHECK(out.summary.claims == meios::completeness::none);
}

TEST_CASE("a sink that has on_loop alone of the optional callbacks gets the loop, and is told of the other streams as before", "[sdf][loop]")
{
    const std::string text = joined("ab bc ac");
    const notes expected   = ended_by({"robot arm", "link a", "link b", "link c", "joint ab", "joint bc", "closing joint ac", "loop ac"}, told_without("7 frames"));
    const include_tree::tree held;
    const loaded_into out = load_into<loop_sink>(written(held, text));
    CHECK(out.told == expected);
    CHECK(out.summary.claims == meios::all_claims);
    CHECK(parsed<loop_sink>(text) == expected);
}

TEMPLATE_TEST_CASE("a model without a loop reaches every sink as before", "[sdf][loop]", plain_sink, misspelled_sink, loop_sink)
{
    const std::string text = joined("ab bc");
    const notes expected   = ended_by({"robot arm", "link a", "link b", "link c", "joint ab", "joint bc"}, told_without("6 frames"));
    const include_tree::tree held;
    const loaded_into out = load_into<TestType>(written(held, text));
    CHECK(out.told == expected);
    CHECK(out.summary.claims == meios::all_claims);
    CHECK(parsed<TestType>(text) == expected);
}

TEST_CASE("the refusal of an unpacked document notes the entry of the archive", "[sdf][loop][unpacked]")
{
    const include_tree::tree held;
    const std::string text = joined("ab bc ac");
    notes told;
    told_log inner(told);
    meios::capturing_log_sink log(inner);
    meios::source_stack sources{unpacked_layer_fixture::layer(held, {{"arm/arm.sdf", text, shelf::listed}})};

    plain_sink loaded{told};
    CHECK(meios::load_sdf_into(meios::served_reference{"arm", "arm.sdf"}, meios::sdf_load_options{}, sources, loaded, log).claims == meios::completeness::none);
    CHECK(told == notes{refusal("1 loop", "crate!/arm/arm.sdf:4")});

    sdf_setup setup;
    setup.document = unpacked_layer_fixture::unpacked_root(held) / "arm" / "arm.sdf";
    setup.sources  = sources;
    CHECK(parsed<plain_sink>(text, setup) == told);
}
