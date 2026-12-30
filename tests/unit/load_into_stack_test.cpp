#include "xacro_include_tree.h"

#include <meios/urdf.h>

#include <meios/io/source_stack.h>
#include <meios/io/directory_source.h>

#include <meios/diagnostic/level.h>
#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/capturing_log_sink.h>

#ifdef MEIOS_TEST_HAS_ROS_PACKAGE
    #include <meios/ros/ros_package_source.h>
#endif

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstdint>
#include <utility>
#include <optional>
#include <algorithm>
#include <filesystem>
#include <functional>
#include <string_view>

namespace
{

struct tally_sink
{
    void on_robot(const meios::robot_info &) { ++robots; }
    void on_material(const meios::material<double> &) { ++materials; }
    void on_link(const meios::link<double> &) { ++links; }
    void on_joint(const meios::joint<double> &) { ++joints; }
    void finish() { finished = true; }
    bool untouched() const { return robots == 0 && materials == 0 && links == 0 && joints == 0 && !finished; }

    std::int32_t robots;
    std::int32_t materials;
    std::int32_t links;
    std::int32_t joints;
    bool finished;
};

struct reporting_layer
{
    reporting_layer(bool complains, meios::log_sink &sink)
            : fails(complains)
            , log(sink)
    {
    }

    meios::capability_descriptor capabilities() const { return {meios::source_kind::memory, false}; }

    std::optional<meios::resolved_asset> locate(std::string_view package, std::string_view)
    {
        if(fails)
            log.get().log(meios::level::error, "the layer could not read package '" + std::string(package) + "'");
        return std::nullopt;
    }

    bool fails;
    std::reference_wrapper<meios::log_sink> log;
};

// The layer is built on the capture it is loaded with, so its errors fall inside the load's window.
template<typename Layer>
struct layered
{
    template<typename... Args>
    explicit layered(Args &&...args)
            : silent()
            , log(silent)
            , sources()
    {
        sources.push_back(meios::source_handle(Layer(std::forward<Args>(args)..., log)));
    }

    meios::log_sink silent;
    meios::capturing_log_sink log;
    meios::source_stack sources;
};

bool agrees(const meios::load_summary &summary, const meios::expected<meios::load_result, meios::load_error> &direct)
{
    REQUIRE(direct.has_value());
    const auto same = [](const auto &left, const auto &right) { return left.code == right.code && left.message == right.message; };
    return std::ranges::equal(summary.diagnostics, direct->diagnostics, same) && summary.claims == direct->claims;
}

std::string mesh_robot(std::string_view filename)
{
    return "<robot name=\"probe\"><link name=\"base\"><visual><geometry><mesh filename=\"" + std::string(filename) + "\"/></geometry></visual></link></robot>";
}

}

TEST_CASE("a named stack loads into a sink and agrees with the stack-taking load", "[urdf][load_urdf_into][stack]")
{
    const std::filesystem::path root{MEIOS_URDF_FIXTURE_DIR};
    layered<meios::directory_source> given{root};
    tally_sink sink{};
    const meios::load_summary summary = meios::load_urdf_into(root / "test-desc.urdf", meios::urdf_load_options{}, given.sources, sink, given.log);

    layered<meios::directory_source> direct{root};
    CHECK(agrees(summary, meios::load_urdf(root / "test-desc.urdf", meios::urdf_load_options{}, direct.sources, direct.log)));
    CHECK(sink.robots == 1);
    CHECK(sink.finished);
}

#ifdef MEIOS_TEST_HAS_ROS_PACKAGE
TEST_CASE("a named stack holding a ROS package source resolves a package mesh for the sink", "[urdf][load_urdf_into][stack][ros]")
{
    const include_tree::tree held;
    held.write("ws/p/package.xml", "<package><name>p</name></package>");
    held.write("ws/p/meshes/a.stl", "solid a\nendsolid a\n");
    const std::filesystem::path document = held.write("doc/robot.urdf", mesh_robot("package://p/meshes/a.stl"));
    const std::vector<std::filesystem::path> roots{held.root() / "ws"}, prefixes;
    layered<meios::ros_package_source> given{roots, prefixes};
    tally_sink sink{};
    const meios::load_summary summary = meios::load_urdf_into(document, meios::urdf_load_options{}, given.sources, sink, given.log);

    layered<meios::ros_package_source> direct{roots, prefixes};
    CHECK(agrees(summary, meios::load_urdf(document, meios::urdf_load_options{}, direct.sources, direct.log)));
    CHECK(has(summary.claims, meios::completeness::deployment_complete));
    CHECK(sink.links == 1);
    CHECK(sink.finished);
}
#endif

TEST_CASE("an error a stack's layer logs refuses the load and leaves the sink untouched", "[urdf][load_urdf_into][stack]")
{
    const include_tree::tree held;
    const std::filesystem::path document = held.write("doc/robot.urdf", mesh_robot("package://p/meshes/a.stl"));
    meios::urdf_load_options opts;
    opts.on_missing = meios::missing_asset::warn;
    layered<reporting_layer> quiet{false};
    REQUIRE(meios::load_urdf(document, opts, quiet.sources, quiet.log).has_value());
    layered<reporting_layer> direct{true};
    REQUIRE_FALSE(meios::load_urdf(document, opts, direct.sources, direct.log).has_value());
    layered<reporting_layer> given{true};
    tally_sink sink{};
    const meios::load_summary summary = meios::load_urdf_into(document, opts, given.sources, sink, given.log);
    CHECK(sink.untouched());
    CHECK(summary.claims == meios::completeness::none);
    CHECK_FALSE(summary.diagnostics.empty());
}
