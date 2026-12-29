#include "bundle_writer_fixture.h"
#include "bundle_writer_joint_fixture.h"

#include <meios/model.h>

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <string>
#include <utility>

namespace
{

using joint_bound = double meios::joint_limits<double>::*;

constexpr std::array<std::pair<joint_bound, const char *>, 4> bounds{{{&meios::joint_limits<double>::lower, "lower"},
                                                                      {&meios::joint_limits<double>::upper, "upper"},
                                                                      {&meios::joint_limits<double>::effort, "effort"},
                                                                      {&meios::joint_limits<double>::velocity, "velocity"}}};

meios::joint<double> limited(meios::joint_kind kind, double lower, double upper, double effort, double velocity)
{
    meios::joint<double> edge = elbow(kind);
    edge.limits               = meios::joint_limits<double>{lower, upper, effort, velocity, false, false, false, false};
    return edge;
}

meios::joint<double> read_back(const std::string &text)
{
    capture_log log;
    const meios::tree<double> robot = reparse(text, log);
    CHECK(log.levels.empty());
    REQUIRE(robot.joints.size() == 1);
    return robot.joints.front();
}

}

TEST_CASE("a bound that is not finite is refused by its name", "[bundle][writer]")
{
    for(const meios::joint_kind kind : {meios::joint_kind::revolute, meios::joint_kind::prismatic})
        for(const auto &[bound, name] : bounds)
            for(const double number : {unbounded, -unbounded, no_number})
            {
                meios::joint<double> edge = elbow(kind);
                (*edge.limits).*bound     = number;
                check_refused(edge, std::string(name) + " limit");
            }
    check_refused(limited(meios::joint_kind::revolute, -unbounded, unbounded, unbounded, unbounded), "lower limit");
}

TEST_CASE("a continuous joint with four finite bounds is written with all of them", "[bundle][writer]")
{
    const written result = flattened(elbow(meios::joint_kind::continuous));
    CHECK(result.status == meios::emit_status::ok);
    CHECK(result.text.find("<limit lower=\"-1.0\" upper=\"1.0\" effort=\"10.0\" velocity=\"20.0\" />") != std::string::npos);
}

TEST_CASE("a continuous joint is refused where only some of its bounds are missing", "[bundle][writer]")
{
    const meios::joint_kind kind = meios::joint_kind::continuous;
    check_refused(limited(kind, -unbounded, 1.0, 10.0, 20.0), "lower limit");
    check_refused(limited(kind, -1.0, unbounded, 10.0, 20.0), "upper limit");
    check_refused(limited(kind, unbounded, unbounded, 10.0, 20.0), "lower limit");
    check_refused(limited(kind, -unbounded, no_number, 10.0, 20.0), "lower limit");
    check_refused(limited(kind, -unbounded, unbounded, unbounded, 20.0), "effort limit");
    check_refused(limited(kind, -unbounded, unbounded, 10.0, unbounded), "velocity limit");
    check_refused(limited(kind, -unbounded, unbounded, -unbounded, -unbounded), "effort limit");
}

TEST_CASE("a continuous joint without any bound is written without a limit, and reads back so", "[bundle][writer]")
{
    const written result = flattened(limited(meios::joint_kind::continuous, -unbounded, unbounded, unbounded, unbounded));
    REQUIRE(result.status == meios::emit_status::ok);
    CHECK(result.records.empty());
    CHECK(result.text.find("<limit") == std::string::npos);

    const meios::joint<double> back = read_back(result.text);
    CHECK(back.kind == meios::joint_kind::continuous);
    CHECK_FALSE(back.limits.has_value());
}

TEST_CASE("a continuous joint without position bounds keeps its effort and velocity", "[bundle][writer]")
{
    const written result = flattened(limited(meios::joint_kind::continuous, -unbounded, unbounded, 10.0, 20.0));
    REQUIRE(result.status == meios::emit_status::ok);
    CHECK(result.records.empty());
    CHECK(result.text.find("<limit effort=\"10.0\" velocity=\"20.0\" />") != std::string::npos);

    const meios::joint<double> back = read_back(result.text);
    CHECK(back.kind == meios::joint_kind::continuous);
    REQUIRE(back.limits.has_value());
    CHECK(back.limits->effort == 10.0);
    CHECK(back.limits->velocity == 20.0);
    CHECK(back.limits->lower_defaulted);
    CHECK(back.limits->upper_defaulted);
}
