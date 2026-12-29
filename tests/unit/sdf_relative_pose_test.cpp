#include "sdf_fixture.h"
#include "sdf_rendered.h"
#include "sdf_placement.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <numbers>
#include <optional>
#include <algorithm>

namespace
{

constexpr double quarter = std::numbers::pi / 2.0;

std::string link(const std::string &name, const std::string &pose, const std::string &body = {})
{
    return "<link name=\"" + name + "\">" + pose + body + "</link>";
}

std::string pose(const std::string &numbers, const std::string &frame = {})
{
    return "<pose degrees=\"true\"" + (frame.empty() ? "" : " relative_to=\"" + frame + '"') + '>' + numbers + "</pose>";
}

std::string shell(const std::string &posed)
{
    return "<visual name=\"shell\">" + posed + whole_geometry + "</visual>";
}

std::string hull(const std::string &posed)
{
    return "<collision name=\"hull\">" + posed + whole_geometry + "</collision>";
}

// The body of the model is the link named tip.
sdf_reading read_links(const std::vector<std::string> &links)
{
    std::string body;
    for(const std::string &one : links)
        body += '\n' + one;
    CAPTURE(body);
    sdf_reading out = read_sdf(in_sdf("<model name=\"arm\" canonical_link=\"tip\">" + body + "</model>"));
    REQUIRE(out.records.empty());
    REQUIRE(out.sink.links.size() == links.size());
    return out;
}

std::vector<sdf_reading> read_both_ways(std::vector<std::string> links)
{
    std::vector<sdf_reading> all{read_links(links)};
    std::ranges::reverse(links);
    all.push_back(read_links(links));
    return all;
}

const meios::link<double> &base_of(const sdf_reading &out)
{
    const auto found = std::ranges::find(out.sink.links, "base", &meios::link<double>::name);
    REQUIRE(found != out.sink.links.end());
    return *found;
}

}

TEST_CASE("a link may be measured in another link, and that one in a third", "[sdf][relative_pose]")
{
    for(const sdf_reading &out : read_both_ways({link("base", pose("0 0 1 0 0 0")), link("arm", pose("1 0 0 0 0 0", "base")), link("tip", pose("0 1 0 0 0 0", "arm"))}))
        check_at(out.sink.frames.at(0).offset, {-1.0, -1.0, -1.0}, about_x(0.0));
}

TEST_CASE("the turns along a chain of links add up", "[sdf][relative_pose]")
{
    const std::string seen = shell(pose("0 0 0.5 0 0 0", "tip")) + hull(pose("0 0 0.5 0 0 0", "tip"));
    for(const sdf_reading &out : read_both_ways({link("base", pose("0 0 1 0 0 90"), seen), link("arm", pose("1 0 0 90 0 0", "base")), link("tip", pose("0 1 0 0 0 0", "arm"))}))
    {
        check_at(out.sink.frames.at(0).offset, {-1.0, -2.0, 0.0}, product(about_x(-quarter), about_z(-quarter)));
        check_at(base_of(out).visuals.at(0).origin, {1.0, -0.5, 1.0}, about_x(quarter));
        check_at(base_of(out).collisions.at(0).origin, {1.0, -0.5, 1.0}, about_x(quarter));
    }
}

TEST_CASE("a visual and a collision may be measured in another link and keep the pose as written", "[sdf][relative_pose]")
{
    const std::string seen = shell(pose("0 0 0.5 0 0 0", "\n tip ")) + hull(pose("0 0 0.5 0 0 0", "tip"));
    for(const sdf_reading &out : read_both_ways({link("base", pose("0 0 1 0 0 0"), seen), link("arm", pose("1 0 0 0 0 0", "base")), link("tip", pose("0 1 0 0 0 0", "arm"))}))
    {
        const meios::link<double> &base = base_of(out);
        check_at(base.visuals.at(0).origin, {1.0, 1.0, 0.5}, about_x(0.0));
        check_at(base.collisions.at(0).origin, {1.0, 1.0, 0.5}, about_x(0.0));
        for(const std::optional<meios::authored_pose<double>> &written : {base.visuals.at(0).authored, base.collisions.at(0).authored})
        {
            REQUIRE(written);
            CHECK(written->relative_to == "tip");
            CHECK(written->translation.x == 0.0);
            CHECK(written->translation.z == 0.5);
            CHECK(written->degrees);
        }
    }
}

TEST_CASE("the frame a link is measured in is kept in the link and in its frame", "[sdf][relative_pose]")
{
    const sdf_reading out = read_links({link("tip", pose("1 0 0 0 0 0", " base ")), link("base", pose("0 0 0 0 0 0", ""))});
    CHECK(out.sink.links.at(0).authored.value().relative_to == "base");
    CHECK(out.sink.frames.at(1).authored.value().relative_to == "base");
    CHECK(out.sink.links.at(1).authored.value().relative_to.empty());
}

TEST_CASE("a visual may be measured in the model", "[sdf][relative_pose]")
{
    const sdf_reading out = read_links({link("tip", pose("1 0 0 0 0 90"), shell(pose("0 0 0 0 0 0", "__model__")))});
    check_at(out.sink.links.at(0).visuals.at(0).origin, {0.0, 1.0, 0.0}, about_z(-quarter));
}

// A pitch of 2 rad lies past a quarter turn, so angles computed from the rotation would be others.
TEST_CASE("naming the default frame passes the written numbers on unchanged", "[sdf][relative_pose]")
{
    const std::string numbers = "\">1 2 3 0.1 2 -4</pose>";
    for(const char *frame : {"tip", " ", ""})
    {
        const std::string posed           = "<pose relative_to=\"" + std::string(frame) + numbers;
        const sdf_reading out             = read_links({link("tip", "<pose>0.1 0.2 7 0.4 0.5 0.6</pose>", shell(posed) + hull(posed))});
        const meios::transform<double> at = out.sink.links.at(0).visuals.at(0).origin;
        CHECK((at.translation.x == 1.0 && at.translation.y == 2.0 && at.translation.z == 3.0));
        CHECK((at.rotation.roll == 0.1 && at.rotation.pitch == 2.0 && at.rotation.yaw == -4.0));
        CHECK(shown(out.sink.links.at(0).collisions.at(0).origin) == shown(at));
    }
    const sdf_reading named   = read_links({link("tip", "<pose relative_to=\"__model__" + numbers)});
    const sdf_reading unnamed = read_links({link("tip", "<pose relative_to=\"" + numbers)});
    CHECK(shown(named.sink.frames.at(0).offset) == shown(unnamed.sink.frames.at(0).offset));
    CHECK(named.sink.links.at(0).authored.value().relative_to == "__model__");
}

TEST_CASE("links in one place have one frame exactly", "[sdf][relative_pose]")
{
    const std::string seen = shell("<pose relative_to=\"base\">1 2 3 0.1 2 -4</pose>");
    const sdf_reading out  = read_links({link("tip", pose("0 0 0 0 0 0", "base"), seen), link("base", pose("0.1 0.2 7 10 20 40"))});
    CHECK(out.sink.links.at(0).visuals.at(0).origin.rotation.pitch == 2.0);
    CHECK(out.sink.links.at(0).visuals.at(0).origin.translation.y == 2.0);
}
