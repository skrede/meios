#include "sdf_fixture.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>

using meios::diagnostic_code;

namespace
{

constexpr meios::strictness settings[] = {meios::strictness::fail, meios::strictness::warn, meios::strictness::skip};

struct owner
{
    std::string naming;
    std::string before;
    std::string after;
};

const std::string inertial_parts = whole_inertial.substr(std::string("<inertial>").size());

// Each has its pose on line 2.
const std::vector<owner> &owners()
{
    static const std::vector<owner> all = {
            {"<model name='arm'>", "<model name=\"arm\">\n", "<link name=\"base\"/></model>"},
            {"<link name='base'>", "<model name=\"arm\"><link name=\"base\">\n", "</link></model>"},
            {"<inertial>", "<model name=\"arm\"><link name=\"base\"><inertial>\n", inertial_parts + "</link></model>"},
            {"<visual name='shell'>", "<model name=\"arm\"><link name=\"base\"><visual name=\"shell\">\n", whole_geometry + "</visual></link></model>"},
            {"<collision name='hull'>", "<model name=\"arm\"><link name=\"base\"><collision name=\"hull\">\n", whole_geometry + "</collision></link></model>"},
    };
    return all;
}

std::string quaternion(const std::string &text)
{
    return "<pose rotation_format='quat_xyzw'>" + text + "</pose>";
}

sdf_reading read_posed(const owner &on, const std::string &pose, meios::strictness strict = meios::strictness::fail)
{
    sdf_setup setup;
    setup.strict = strict;
    return read_sdf(in_sdf(on.before + pose + on.after), setup);
}

// The specification gives the pose of an inertial no relative_to, so the attribute is unknown there besides.
std::size_t unlisted(const owner &on, const std::string &pose)
{
    return on.naming == "<inertial>" && pose.find("relative_to") != std::string::npos ? 1 : 0;
}

void check_refused(const std::vector<owner> &refusing, const std::vector<std::string> &poses, diagnostic_code code, const std::string &naming = {})
{
    for(const owner &on : refusing)
        for(const std::string &pose : poses)
            for(const meios::strictness strict : settings)
            {
                CAPTURE(on.naming, pose);
                const sdf_reading out = read_posed(on, pose, strict);
                CHECK(out.sink.calls.empty());
                CHECK(out.errors == 1);
                REQUIRE(out.records.size() == 1 + unlisted(on, pose));
                CHECK(coded(out, diagnostic_code::unknown_attribute, "'relative_to'") == unlisted(on, pose));
                CHECK(out.records.back().code == code);
                CHECK(out.records.back().loc.line == 2);
                CHECK(out.records.back().message.find(on.naming) != std::string::npos);
                CHECK(out.records.back().message.find(naming) != std::string::npos);
            }
}

}

TEST_CASE("the identity is a pose wherever one may stand, however it is written", "[sdf][pose]")
{
    const std::vector<std::string> poses = {
            "",
            "<pose/>",
            "<pose> <!-- none --> </pose>",
            "<pose>0 0 0 0 0 0</pose>",
            "<pose>0 0 0 0 -0.0 0</pose>",
            "<pose>\n0 0 0\n+0 0.0 0e3 <!-- m and rad --></pose>",
            "<pose degrees='true'>0 0 0 0 0 0</pose>",
            "<pose degrees=' 0 '>0 0 0 0 0 0</pose>",
            "<pose degrees=''/>",
            "<pose relative_to=''>0 0 0 0 0 0</pose>",
            "<pose rotation_format='euler_rpy'>0 0 0 0 0 0</pose>",
            quaternion(""),
            quaternion("0 0 0 0 0 0 1"),
            quaternion("0 0 0 0 0 0 -2"),
            "<pose rotation_format='quat_xyzw' degrees='false'>0 0 0 0 0 0 1</pose>",
    };
    for(const owner &on : owners())
        for(const std::string &pose : poses)
        {
            CAPTURE(on.naming, pose);
            const sdf_reading out = read_posed(on, pose);
            CHECK(out.records.size() == unlisted(on, pose));
            CHECK(parsed_whole(out) == (unlisted(on, pose) == 0));
            CHECK(out.errors == 0);
            CHECK(out.sink.links.size() == 1);
        }
}

TEST_CASE("the pose of an inertial is measured in its link and in no named frame", "[sdf][pose]")
{
    for(const char *frame : {"tool", "base", "__model__"})
        for(const char *numbers : {"/>", ">0 0 0 0 0 0</pose>", ">0 0 1 0 0 0</pose>"})
            check_refused({owners()[2]}, {"<pose relative_to='" + std::string(frame) + "'" + numbers}, diagnostic_code::unsupported_construct, "'" + std::string(frame) + "'");
}

TEST_CASE("a pose in a frame that is not there is refused on every other element", "[sdf][pose]")
{
    const std::vector<std::string> poses = {"<pose relative_to='tool'>0 0 0 0 0 0</pose>", "<pose relative_to='tool'/>", "<pose relative_to='tool'>0 0 1 0 0 0</pose>"};
    check_refused({owners()[0], owners()[1], owners()[3], owners()[4]}, poses, diagnostic_code::unknown_frame, "'tool'");
}

TEST_CASE("a pose that cannot be read is malformed whatever is wrong with it", "[sdf][pose]")
{
    check_refused(owners(),
                  {"<pose>0 0 0</pose>", "<pose>0 0 0 0 0 x</pose>", "<pose>0 0 0 0 0 inf</pose>", "<pose>0 0 0 0 0 nan</pose>", "<pose>0 0 0 0 0 0 1</pose>",
                   quaternion("0 0 0 0 0 0 0"), quaternion("0 0 0 0 0 0"), "<pose rotation_format='matrix'>0 0 0 0 0 0</pose>", "<pose degrees='yes'>0 0 0 0 0 0</pose>",
                   "<pose rotation_format='quat_xyzw' degrees='true'>0 0 0 0 0 0 1</pose>", "<pose rotation_format='quat_xyzw' degrees='1'>1 2 3 0 0 0.6 0.8</pose>",
                   "<pose rotation_format='quat_xyzw' degrees='true'/>", "<pose relative_to='tool'>0 0 0</pose>"},
                  diagnostic_code::malformed_pose);
}

TEST_CASE("numbers of a pose that something else splits are not joined", "[sdf][pose]")
{
    const sdf_reading out = read_posed(owners().front(), "<pose>0 0 0 0 0 0<sim:note/>0</pose>");
    CHECK(coded(out, diagnostic_code::malformed_pose) == 1);
    CHECK(out.sink.calls.empty());
}

TEST_CASE("the pose of a sensor or of an unmodeled element is delivered and not judged", "[sdf][pose]")
{
    for(const char *pose : {"<pose>1 2 3 0 0 0</pose>", "<pose relative_to='tool'>0 0 0</pose>", "<pose rotation_format='matrix'>x</pose>"})
    {
        CAPTURE(pose);
        const sdf_reading sensor = read_sdf(in_link("<sensor name=\"imu0\" type=\"imu\">" + std::string(pose) + "</sensor>"));
        CHECK(sensor.records.empty());
        CHECK(placed(sensor) == std::vector<std::string>{"sensor @ link:base:0:"});
        const sdf_reading light = read_sdf(in_link("<light name=\"lamp\" type=\"point\">" + std::string(pose) + "</light>"));
        CHECK(light.errors == 0);
        CHECK(placed(light) == std::vector<std::string>{"light @ link:base:0:"});
    }
}

TEST_CASE("every pose that cannot be read is reported at its own line", "[sdf][pose]")
{
    const std::string short_of = "\n<pose>0 0 1</pose>";
    const sdf_reading out      = read_sdf(in_model(short_of + "<link name=\"a\">" + short_of + "</link><link name=\"b\">" + short_of + "</link>"));
    REQUIRE(out.records.size() == 3);
    for(std::int32_t at = 0; at < 3; ++at)
        CHECK(out.records[static_cast<std::size_t>(at)].loc.line == at + 2);
    CHECK(out.sink.calls.empty());
}
