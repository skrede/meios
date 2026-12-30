#include "sdf_tree.h"
#include "sdf_fixture.h"
#include "sdf_rendered.h"
#include "sdf_placement.h"

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <string>
#include <vector>
#include <numbers>
#include <variant>
#include <optional>

using meios::frame_kind;
using meios::diagnostic_code;

namespace
{

constexpr double quarter = std::numbers::pi / 2.0;

sdf_reading read_at(const std::string &text, meios::strictness strict)
{
    sdf_setup setup;
    setup.strict = strict;
    return read_sdf(text, setup);
}

sdf_reading read_frames(const std::string &text, meios::strictness strict = meios::strictness::fail)
{
    CAPTURE(text);
    sdf_reading out = read_at(text, strict);
    REQUIRE(out.records.empty());
    REQUIRE(out.sink.frames.size() == out.sink.links.size() + 1);
    return out;
}

std::vector<std::string> named(const sdf_reading &out)
{
    std::vector<std::string> all;
    for(const meios::frame<double> &one : out.sink.frames)
        all.push_back(one.name + " in " + one.body);
    return all;
}

// The one record stands where the marker does.
void check_refused(const std::string &text, diagnostic_code code, const std::string &marker)
{
    for(const meios::strictness strict : {meios::strictness::fail, meios::strictness::warn, meios::strictness::skip})
    {
        CAPTURE(text);
        const sdf_reading out = read_at(text, strict);
        CHECK(out.sink.calls.empty());
        CHECK(out.sink.frames.empty());
        CHECK(out.errors == 1);
        REQUIRE(out.records.size() == 1);
        CHECK(out.records.front().code == code);
        CHECK(spot(out.records.front().loc) == spot(text, marker));
    }
}

struct ordered_recorder : sdf_recorder
{
    void on_frame(const meios::frame<double> &item)
    {
        calls.push_back("frame " + item.name);
    }
};

}

TEST_CASE("the model has a frame, and then each link in document order", "[sdf][frame]")
{
    const std::string text = in_model("\n<link name=\"base\"><pose>1 0 0 0 0 0</pose></link>\n<link name=\"arm\"/>");
    const sdf_reading out  = read_frames(text);
    CHECK(named(out) == std::vector<std::string>{"__model__ in base", "base in base", "arm in arm"});
    CHECK(out.sink.frames[0].kind == frame_kind::model);
    CHECK(out.sink.frames[1].kind == frame_kind::link);
    CHECK(out.sink.frames[2].kind == frame_kind::link);
    CHECK(spot(out.sink.frames[0].origin_loc.value()) == spot(text, "model name"));
    CHECK(spot(out.sink.frames[1].origin_loc.value()) == spot(text, "link name=\"base\""));
    CHECK(spot(out.sink.frames[2].origin_loc.value()) == spot(text, "link name=\"arm\""));
}

TEST_CASE("the frame of the model is placed in its body, and a link's in itself", "[sdf][frame]")
{
    const sdf_reading out = read_frames(in_model("<link name=\"base\"><pose>1 0 0 0 0 0</pose></link><link name=\"arm\"><pose>0.1 0.2 7 0.4 0.5 0.6</pose></link>"));
    check_at(out.sink.frames[0].offset, {-1.0, 0.0, 0.0}, about_x(0.0));
    check_identity(out.sink.frames[1].offset);
    check_identity(out.sink.frames[2].offset);
}

TEST_CASE("the frame of the model is turned back where its body is turned", "[sdf][frame]")
{
    const sdf_reading out = read_frames(in_link("<pose degrees=\"true\">1 0 0 0 0 90</pose>"));
    check_at(out.sink.frames[0].offset, {0.0, 1.0, 0.0}, about_z(-quarter));
    const sdf_reading two = read_frames(in_link("<pose degrees=\"true\">1 2 3 90 0 90</pose>"));
    check_at(two.sink.frames[0].offset, {-2.0, -3.0, -1.0}, product(about_x(-quarter), about_z(-quarter)));
}

TEST_CASE("the pose of a link is kept in the link and in its frame", "[sdf][frame]")
{
    const sdf_reading out = read_frames(in_link("\n<pose degrees=\"true\">1 2 3 10 20 40</pose>"));
    for(const std::optional<meios::authored_pose<double>> &written : {out.sink.links[0].authored, out.sink.frames[1].authored})
    {
        REQUIRE(written);
        CHECK(written->translation.z == 3.0);
        CHECK(std::get<meios::rpy<double>>(written->rotation).yaw == 40.0);
        CHECK(written->degrees);
        CHECK(written->loc.line == 2);
    }
    CHECK_FALSE(out.sink.frames[0].authored);
}

TEST_CASE("the pose of a link moves nothing in the link", "[sdf][frame]")
{
    const std::string posed = "<pose>1 2 3 0.4 0.5 0.6</pose>";
    const std::string shell = "<visual name=\"shell\"><pose>0 0 5 0.1 0 0</pose>" + whole_geometry + "</visual>";
    const sdf_reading out   = read_frames(in_link(posed + whole_inertial + shell));
    CHECK(out.sink.links[0].visuals.at(0).origin.translation.z == 5.0);
    CHECK(out.sink.links[0].visuals.at(0).origin.translation.x == 0.0);
    CHECK(out.sink.links[0].visuals.at(0).origin.rotation.roll == 0.1);
    check_identity(out.sink.links[0].body.value().origin);
}

TEST_CASE("a frame without a pose has none written, and a blank one is the identity", "[sdf][frame]")
{
    CHECK_FALSE(read_frames(in_link("")).sink.frames[1].authored);
    const sdf_reading blank = read_frames(in_link("<pose/>"));
    REQUIRE(blank.sink.frames[1].authored);
    CHECK(std::get<meios::rpy<double>>(blank.sink.frames[1].authored->rotation).yaw == 0.0);
}

TEST_CASE("a body at the origin of the model has the model's frame exactly", "[sdf][frame]")
{
    for(const char *pose : {"", "<pose/>", "<pose>0 0 0 0 0 0</pose>", "<pose rotation_format=\"quat_xyzw\">0 0 0 0 0 0 -3</pose>"})
        check_identity(read_frames(in_link(pose)).sink.frames[0].offset);
}

TEST_CASE("frames arrive after the links and before the extensions", "[sdf][frame]")
{
    ordered_recorder sink;
    sdf_session(sdf_setup{}).parse(in_model("<sim:tag/><link name=\"zeta\"/><link name=\"alpha\"/>"), sink);
    CHECK(sink.calls == std::vector<std::string>{"robot arm", "link zeta", "link alpha", "frame __model__", "frame zeta", "frame alpha", "extension tag", "finish"});
}

TEST_CASE("the pose of the model is kept in its frame and moves the floating roots alone", "[sdf][frame]")
{
    const std::string links = "<link name=\"base\"><pose>1 0 0 0 0 0.5</pose>" + whole_inertial + "</link><link name=\"arm\"/>";
    const sdf_reading plain = read_frames(in_model(links));
    sdf_reading posed       = read_frames(in_model(links + "\n<pose relative_to=\"\">0 0 5 0 0 0.25</pose>"));
    REQUIRE(posed.sink.frames[0].authored);
    CHECK(posed.sink.frames[0].authored->translation.z == 5.0);
    CHECK(std::get<meios::rpy<double>>(posed.sink.frames[0].authored->rotation).yaw == 0.25);
    CHECK(posed.sink.frames[0].authored->loc.line == 2);
    REQUIRE(posed.sink.floating_roots.size() == 2);
    check_at(posed.sink.floating_roots[0].initial, {std::cos(0.25), std::sin(0.25), 5.0}, about_z(0.75));
    check_at(posed.sink.floating_roots[1].initial, {0.0, 0.0, 5.0}, about_z(0.25));
    posed.sink.floating_roots = plain.sink.floating_roots;
    posed.sink.frames[0].authored.reset();
    CHECK(rendered(posed) == rendered(plain));
}

TEST_CASE("a pose of the model in a named frame is refused at the name", "[sdf][frame]")
{
    for(const char *name : {"base", "__model__", "world"})
        check_refused(in_model("<link name=\"base\"/>\n<pose relative_to=\"" + std::string(name) + "\">0 0 0 0 0 0</pose>"), diagnostic_code::unknown_frame, std::string(name) + "\">0");
}

TEST_CASE("the canonical link is the body of the model, and the first link where none is named", "[sdf][frame]")
{
    const std::string links = "<link name=\"base\"/><link name=\"tip\"><pose>0 0 2 0 0 0</pose></link></model>";
    for(const char *named : {" canonical_link=\"tip\"", " canonical_link=\" tip\n\"", " canonical_link=\"tip\" canonical_link=\"\""})
    {
        const sdf_reading out = read_frames(in_sdf("<model name=\"arm\"" + std::string(named) + ">" + links), meios::strictness::skip);
        CHECK(out.sink.frames[0].body == "tip");
        check_at(out.sink.frames[0].offset, {0.0, 0.0, -2.0}, about_x(0.0));
        CHECK(out.sink.extensions.empty());
    }
    for(const char *none : {"", " canonical_link=\"\"", " canonical_link=\" \"", " canonical_link=\"\" canonical_link=\"tip\""})
        CHECK(read_frames(in_sdf("<model name=\"arm\"" + std::string(none) + ">" + links), meios::strictness::skip).sink.frames[0].body == "base");
}

TEST_CASE("a canonical link that is no link of the model is refused at its name", "[sdf][frame]")
{
    for(const char *name : {"none", "__model__", "arm", "Base", "world"})
        check_refused(in_sdf("<model name=\"arm\"\n canonical_link=\"" + std::string(name) + "\"><link name=\"base\"/></model>"), diagnostic_code::unknown_frame,
                      std::string(name) + "\"><link");
}

TEST_CASE("a body too far away to be measured from is refused at its pose", "[sdf][frame]")
{
    const std::string far = "\n<pose degrees=\"true\">1.7e308 1.7e308 0 0 0 45</pose>";
    check_refused(in_link(far), diagnostic_code::malformed_pose, "pose degrees");
    CHECK(read_frames(in_model("<link name=\"base\"/><link name=\"tip\">" + far + "</link>")).sink.frames[0].body == "base");
    CHECK(read_frames(in_link("<pose>1e308 0 0 0 0 0</pose>")).sink.frames[0].offset.translation.x == -1e308);
}
