#include "field_probe.h"
#include "profile_fixture.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <algorithm>

using probe::errors;
using probe::fixture;
using probe::mentions;
using probe::outcome;
using probe::walk;

namespace
{

std::string joint_of(const std::string &kind, const std::string &axis)
{
    return "  <link name=\"base\"/>\n  <link name=\"tip\"/>\n  <joint name=\"j\" type=\"" + kind
        + "\">\n    <parent link=\"base\"/>\n    <child link=\"tip\"/>\n" + axis
        + "    <limit effort=\"1\" velocity=\"1\" lower=\"0\" upper=\"1\"/>\n  </joint>\n";
}

meios::expected<meios::load_result, meios::load_error> load_profile(const std::string &name)
{
    return meios::load_urdf(fixture(name));
}

template <typename Record>
std::size_t zero_axis_warnings(const std::vector<Record> &records)
{
    return static_cast<std::size_t>(std::count_if(records.begin(), records.end(), [](const Record &r) {
        return r.lvl == meios::level::warn && r.code == meios::diagnostic_code::zero_axis;
    }));
}

profile::outcome load_under(const std::string &name, meios::strictness strict)
{
    meios::urdf_load_options opts;
    opts.strict = strict;
    return profile::load_fixture(name, opts);
}

bool is_zero(const meios::vector3<double> &axis)
{
    return axis.x == 0.0 && axis.y == 0.0 && axis.z == 0.0;
}

}

TEST_CASE("every joint kind that uses its axis loads a zero one with one warning", "[urdf][axis]")
{
    for(const char *kind : { "revolute", "continuous", "prismatic", "planar" })
    {
        for(meios::strictness strict :
            { meios::strictness::fail, meios::strictness::warn, meios::strictness::skip })
        {
            INFO(kind);
            const outcome out = walk(joint_of(kind, "    <axis xyz=\"0 0 0\"/>\n"), strict);
            REQUIRE(errors(out) == 0);
            REQUIRE(zero_axis_warnings(out.notes) == 1);
            REQUIRE(is_zero(out.robot.joints.at(0).axis));
        }
    }
}

TEST_CASE("the two kinds the wiki excludes from the axis field accept a zero axis",
          "[urdf][axis]")
{
    for(const char *kind : { "fixed", "floating" })
    {
        INFO(kind);
        const outcome out = walk(joint_of(kind, "    <axis xyz=\"0 0 0\"/>\n"),
                                 meios::strictness::fail);
        REQUIRE(errors(out) == 0);
        REQUIRE_FALSE(mentions(out, meios::diagnostic_code::zero_axis));
        REQUIRE(out.robot.joints.size() == 1);
    }
}

TEST_CASE("the two kinds the wiki excludes from the axis field accept a coordinate-less one silently",
          "[urdf][axis]")
{
    for(const char *kind : { "fixed", "floating" })
    {
        INFO(kind);
        const outcome out = walk(joint_of(kind, "    <axis/>\n"), meios::strictness::fail);
        REQUIRE(out.notes.empty());
        REQUIRE(is_zero(out.robot.joints.at(0).axis));
    }
}

TEST_CASE("a zero axis on a fixed joint loads clean through the whole entry point",
          "[urdf][axis]")
{
    const meios::expected<meios::load_result, meios::load_error> loaded =
        load_profile("zero_axis_fixed.urdf");

    REQUIRE(loaded);
    REQUIRE(loaded->robot.joints.size() == 1);
}

TEST_CASE("a zero axis on a turning joint loads with one warning at a real location",
          "[urdf][axis]")
{
    for(const char *name : { "zero_axis_revolute.urdf", "zero_axis_prismatic.urdf" })
    {
        for(meios::strictness strict : { meios::strictness::fail, meios::strictness::warn })
        {
            INFO(name);
            const profile::outcome loaded = load_under(name, strict);
            REQUIRE(loaded.succeeded);
            REQUIRE(profile::errors(loaded.diagnostics) == 0);
            REQUIRE(zero_axis_warnings(loaded.diagnostics) == 1);
            REQUIRE(profile::located(loaded.diagnostics, meios::level::warn, "zero_axis"));
            REQUIRE(meios::has(loaded.claims, meios::completeness::parsed));
        }
    }
}

TEST_CASE("a non-unit axis reaches the record with the components the author wrote",
          "[urdf][axis]")
{
    const meios::expected<meios::load_result, meios::load_error> loaded =
        load_profile("non_unit_axis.urdf");

    REQUIRE(loaded);
    const meios::vector3<double> &axis = loaded->robot.joints.at(0).axis;
    REQUIRE(axis.x == 0.0);
    REQUIRE(axis.y == 0.0);
    REQUIRE(axis.z == 2.0);
}

TEST_CASE("an axis element carrying no coordinates loads the zero vector with the same warning",
          "[urdf][axis]")
{
    const profile::outcome loaded = load_under("axis_no_xyz.urdf", meios::strictness::fail);

    REQUIRE(loaded.succeeded);
    REQUIRE(profile::errors(loaded.diagnostics) == 0);
    REQUIRE(zero_axis_warnings(loaded.diagnostics) == 1);
    REQUIRE(profile::located(loaded.diagnostics, meios::level::warn, "zero_axis"));
    REQUIRE(is_zero(loaded.robot.joints.at(0).axis));
}

TEST_CASE("a joint declaring no axis element at all keeps the documented default",
          "[urdf][axis]")
{
    const outcome out = walk(joint_of("revolute", ""), meios::strictness::fail);

    REQUIRE(errors(out) == 0);
    REQUIRE(out.robot.joints.at(0).axis.x == 1.0);
    REQUIRE(out.robot.joints.at(0).axis.y == 0.0);
    REQUIRE(out.robot.joints.at(0).axis.z == 0.0);
}
