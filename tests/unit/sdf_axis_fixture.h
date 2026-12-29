#ifndef HPP_GUARD_MEIOS_UNIT_SDF_AXIS_FIXTURE_H
#define HPP_GUARD_MEIOS_UNIT_SDF_AXIS_FIXTURE_H

#include "sdf_fixture.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

namespace
{

const std::vector<std::string> moving_types = {"revolute", "continuous", "prismatic"};

// What neither a bound nor a term of the dynamics can be. The last three are two numbers out of range, and one in pieces.
const std::vector<std::string> unreadable = {"nan", "-nan", "x", "1.5rad", "+-1", "--inf", "infinit", "1e999", "-1e999", "1<sim:x/>2"};

inline std::string element(const std::string &name, const std::string &text)
{
    return '<' + name + '>' + text + "</" + name + '>';
}

inline std::string in_axis(const std::string &body, const std::string &type = "revolute")
{
    return in_joint("<axis><xyz>0 0 1</xyz>" + body + "</axis>", type);
}

inline meios::joint<double> only_joint(const std::string &text)
{
    CAPTURE(text);
    const sdf_reading out = read_sdf(text);
    CHECK(out.records.empty());
    CHECK(out.claims == meios::all_claims);
    REQUIRE(out.sink.joints.size() == 1);
    REQUIRE(out.sink.joints.front().limits);
    return out.sink.joints.front();
}

}

#endif
