#include "sdf_tree.h"
#include "sdf_fixture.h"
#include "sdf_refused.h"
#include "sdf_rendered.h"
#include "sdf_placement.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <numbers>
#include <variant>
#include <algorithm>

using meios::frame_kind;

namespace
{

constexpr double quarter = std::numbers::pi / 2.0;

std::string link(const std::string &name, const std::string &body = {})
{
    return "<link name=\"" + name + "\">" + body + "</link>";
}

std::string tool(const std::string &attributes, const std::string &body = {}, const std::string &name = "tool")
{
    return "<frame name=\"" + name + '"' + attributes + ">" + body + "</frame>";
}

std::string pose(const std::string &numbers, const std::string &frame = {})
{
    return "<pose degrees=\"true\"" + (frame.empty() ? "" : " relative_to=\"" + frame + '"') + '>' + numbers + "</pose>";
}

std::string shell(const std::string &posed)
{
    return "<visual name=\"shell\">" + posed + whole_geometry + "</visual>";
}

const std::string on_arm = " attached_to=\"arm\"";
const std::string arm    = link("arm", pose("0 0 10 0 0 0"));

// The body of the model is the link named base.
sdf_reading read_parts(const std::vector<std::string> &parts)
{
    std::string body;
    for(const std::string &one : parts)
        body += '\n' + one;
    CAPTURE(body);
    sdf_reading out = read_sdf(in_sdf("<model name=\"robot\" canonical_link=\"base\">" + body + "</model>"));
    REQUIRE(out.records.empty());
    REQUIRE(out.sink.frames.size() == parts.size() + 1);
    return out;
}

std::vector<sdf_reading> read_both_ways(std::vector<std::string> parts)
{
    std::vector<sdf_reading> all{read_parts(parts)};
    std::ranges::reverse(parts);
    all.push_back(read_parts(parts));
    return all;
}

const meios::frame<double> &frame_of(const sdf_reading &out, const std::string &name = "tool")
{
    const auto found = std::ranges::find(out.sink.frames, name, &meios::frame<double>::name);
    REQUIRE(found != out.sink.frames.end());
    return *found;
}

const meios::transform<double> &shell_of(const sdf_reading &out)
{
    const auto found = std::ranges::find(out.sink.links, "base", &meios::link<double>::name);
    REQUIRE(found != out.sink.links.end());
    return found->visuals.at(0).origin;
}

}

TEST_CASE("a frame is placed in the link it is attached to", "[sdf][named_frame]")
{
    for(const sdf_reading &out : read_both_ways({link("base"), arm, tool(on_arm, pose("1 0 0 0 0 0"))}))
    {
        CHECK(frame_of(out).kind == frame_kind::explicit_frame);
        CHECK(frame_of(out).body == "arm");
        check_at(frame_of(out).offset, {1.0, 0.0, 0.0}, about_x(0.0));
        REQUIRE(frame_of(out).authored);
        CHECK(frame_of(out).authored->relative_to.empty());
        CHECK(frame_of(out).authored->translation.x == 1.0);
    }
}

TEST_CASE("a frame may be measured in another frame than the one it is attached to", "[sdf][named_frame]")
{
    for(const sdf_reading &out : read_both_ways({link("base"), arm, tool(on_arm, pose("1 0 10 0 0 0", "base"))}))
    {
        CHECK(frame_of(out).body == "arm");
        check_at(frame_of(out).offset, {1.0, 0.0, 0.0}, about_x(0.0));
        CHECK(frame_of(out).authored.value().relative_to == "base");
        CHECK(frame_of(out).authored->translation.z == 10.0);
    }
}

TEST_CASE("a visual and a link may be measured in a frame", "[sdf][named_frame]")
{
    const std::string seen = shell(pose("0 1 0 0 0 0", "tool"));
    for(const sdf_reading &out : read_both_ways({link("base", seen), arm, tool(on_arm, pose("1 0 0 0 0 0"))}))
        check_at(shell_of(out), {1.0, 1.0, 10.0}, about_x(0.0));
    for(const sdf_reading &out : read_both_ways({link("base", pose("0 1 0 0 0 0", "tool")), arm, tool(on_arm, pose("1 0 0 0 0 0"))}))
        check_at(frame_of(out, "__model__").offset, {-1.0, -1.0, -10.0}, about_x(0.0));
}

TEST_CASE("the body of a frame is the link its attachments lead to", "[sdf][named_frame]")
{
    for(const sdf_reading &out : read_both_ways({link("base"), arm, tool(on_arm, pose("1 0 0 0 0 0")), tool(" attached_to=\"\n tool \"", pose("0 1 0 0 0 0"), "tip"),
                                                 tool("", pose("0 0 3 0 0 0"), "eye"), tool(" attached_to=\"eye\"", {}, "lens")}))
    {
        CHECK(frame_of(out, "tip").body == "arm");
        check_at(frame_of(out, "tip").offset, {1.0, 1.0, 0.0}, about_x(0.0));
        CHECK(frame_of(out, "eye").body == "base");
        CHECK(frame_of(out, "lens").body == "base");
        check_at(frame_of(out, "lens").offset, {0.0, 0.0, 3.0}, about_x(0.0));
        CHECK_FALSE(frame_of(out, "lens").authored);
    }
}

TEST_CASE("the turns of a link and of a frame add up", "[sdf][named_frame]")
{
    const std::string seen   = shell(pose("0 1 0 0 0 0", "tool"));
    const std::string turned = link("arm", pose("0 0 10 0 0 90"));
    for(const sdf_reading &out : read_both_ways({link("base", seen), turned, tool(on_arm, pose("1 0 0 90 0 0"))}))
    {
        check_at(frame_of(out).offset, {1.0, 0.0, 0.0}, about_x(quarter));
        check_at(shell_of(out), {0.0, 1.0, 11.0}, product(about_z(quarter), about_x(quarter)));
    }
    for(const sdf_reading &out : read_both_ways({link("base"), turned, tool(on_arm, pose("1 0 10 90 0 0", "__model__"))}))
        check_at(frame_of(out).offset, {0.0, -1.0, 0.0}, product(about_z(-quarter), about_x(quarter)));
}

TEST_CASE("naming the frame of the model, or nothing, changes no resolved value", "[sdf][named_frame]")
{
    const std::string base    = link("base", pose("0.1 0.2 7 10 20 40"));
    const std::string numbers = "1 2 3 50 60 70";
    const sdf_reading plain   = read_parts({base, tool("", pose(numbers))});
    for(const std::string attached : {" attached_to=\"__model__\"", " attached_to=\"\"", " attached_to=\" \"", ""})
        for(const std::string measured : {"__model__", ""})
        {
            const sdf_reading out = read_parts({base, tool(attached, pose(numbers, measured))});
            CHECK(frame_of(out).body == "base");
            CHECK(shown(frame_of(out).offset) == shown(frame_of(plain).offset));
            CHECK(frame_of(out).authored.value().relative_to == measured);
        }
}

TEST_CASE("a frame in the place of its body has the body's frame exactly", "[sdf][named_frame]")
{
    const sdf_reading out = read_parts({link("base", pose("0.1 0.2 7 10 20 40")), tool(" attached_to=\"base\""), tool(" attached_to=\"tool\"", "<pose/>", "tip")});
    check_identity(frame_of(out).offset);
    check_identity(frame_of(out, "tip").offset);
}

TEST_CASE("the named frames arrive after those of the links, each at its line", "[sdf][named_frame]")
{
    const sdf_reading out = read_parts({tool("", {}, "zeta"), link("base"), tool("", {}, "alpha"), arm});
    std::vector<std::string> found;
    for(const meios::frame<double> &one : out.sink.frames)
        found.push_back(one.name + ' ' + spot(one.origin_loc.value()));
    CHECK(found == std::vector<std::string>{"__model__ 1:42", "base 3:2", "arm 5:2", "zeta 2:2", "alpha 4:2"});
}

TEST_CASE("a frame is no canonical link", "[sdf][named_frame]")
{
    const std::string text = in_sdf("<model name=\"robot\"\n canonical_link=\"tool\">" + link("base") + tool(" attached_to=\"base\"") + "</model>");
    check_refused(text, meios::diagnostic_code::unknown_frame, "'canonical_link'");
    CHECK(spot(read_sdf(text).records.at(0).loc) == spot(text, "tool\">"));
}
