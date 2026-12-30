#ifndef HPP_GUARD_MEIOS_UNIT_BUNDLE_WRITER_JOINT_FIXTURE_H
#define HPP_GUARD_MEIOS_UNIT_BUNDLE_WRITER_JOINT_FIXTURE_H

#include <meios/io.h>
#include <meios/model.h>
#include <meios/bundle.h>

#include <meios/diagnostic/capturing_log_sink.h>

#include <catch2/catch_test_macros.hpp>

#include <limits>
#include <string>
#include <vector>
#include <sstream>
#include <filesystem>

namespace
{

inline constexpr double unbounded = std::numeric_limits<double>::infinity();
inline constexpr double no_number = std::numeric_limits<double>::quiet_NaN();

struct written
{
    meios::emit_status status;
    std::string text;
    std::vector<meios::captured_diagnostic> records;
};

inline meios::joint<double> elbow(meios::joint_kind kind)
{
    meios::joint<double> edge{};
    edge.name       = "elbow";
    edge.kind       = kind;
    edge.parent     = "upper";
    edge.child      = "lower";
    edge.axis       = {0.0, 0.0, 1.0};
    edge.limits     = meios::joint_limits<double>{-1.0, 1.0, 10.0, 20.0, false, false, false, false};
    edge.dyn        = meios::dynamics<double>{0.5, 0.25, 0.0, 0.0};
    edge.origin_loc = meios::source_location{"arm.sdf", 7, 3};
    return edge;
}

inline meios::model<double> arm_with(const meios::joint<double> &edge)
{
    meios::model<double> robot{};
    robot.name                      = "arm";
    robot.links.emplace_back().name = "upper";
    robot.links.emplace_back().name = "lower";
    robot.joints.push_back(edge);
    return robot;
}

inline written flattened_model(const meios::model<double> &robot)
{
    meios::log_sink silent;
    meios::capturing_log_sink log{silent};
    std::ostringstream out;
    const meios::emit_status status = meios::flatten(robot, out, log).status;
    return {status, out.str(), log.records()};
}

template<typename Robot>
written bundled_model(const Robot &robot, const std::filesystem::path &root)
{
    meios::log_sink silent;
    meios::capturing_log_sink log{silent};
    meios::source_stack sources;
    meios::scanner_registry registry;
    meios::emit_result out{meios::emit_status::ok, 0, 0};
    meios::bundle_to_folder(robot, sources, registry, {root, "arm", meios::collision_options{false}, false}, out, log);
    CHECK(log.errors() == log.size());
    return {out.status, {}, log.records()};
}

inline written flattened(const meios::joint<double> &edge)
{
    return flattened_model(arm_with(edge));
}

inline void check_refused(const meios::joint<double> &edge, const std::string &fault, meios::diagnostic_code code = meios::diagnostic_code::unwritable_model)
{
    CAPTURE(fault);
    const written result = flattened(edge);
    CHECK(result.status == meios::emit_status::unwritable);
    CHECK(result.text.empty());
    REQUIRE(result.records.size() == 1);
    CHECK(result.records.front().code == code);
    CHECK(result.records.front().loc.line == 7);
    CHECK(result.records.front().message.find("joint 'elbow'") != std::string::npos);
    CHECK(result.records.front().message.find(fault) != std::string::npos);
}

}

#endif
