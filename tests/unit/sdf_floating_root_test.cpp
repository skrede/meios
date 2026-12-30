#include "sdf_fixture.h"
#include "sdf_refused.h"
#include "sdf_placement.h"

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <string>
#include <vector>
#include <numbers>
#include <variant>

using meios::diagnostic_code;

namespace
{

constexpr double quarter = std::numbers::pi / 2.0;

const std::string far_pose = "<pose>1.5e308 0 0 0 0 0</pose>";

std::string pose(const std::string &numbers, const std::string &frame = {})
{
    return "<pose degrees=\"true\"" + (frame.empty() ? "" : " relative_to=\"" + frame + '"') + '>' + numbers + "</pose>";
}

std::string link_text(const std::string &name, const std::string &body = {})
{
    return "<link name=\"" + name + "\">" + body + "</link>";
}

std::string joint(const std::string &name, const std::string &parent, const std::string &child)
{
    return "<joint name=\"" + name + "\" type=\"fixed\"><parent>" + parent + "</parent><child>" + child + "</child></joint>";
}

std::vector<meios::floating_root<double>> roots_of(const std::string &body)
{
    CAPTURE(body);
    const sdf_reading out = read_sdf(in_model(body));
    CHECK(out.records.empty());
    CHECK(out.claims == meios::all_claims);
    return out.sink.floating_roots;
}

std::vector<std::string> names_of(const std::string &body)
{
    std::vector<std::string> names;
    for(const meios::floating_root<double> &one : roots_of(body))
        names.push_back(one.link);
    return names;
}

meios::transform<double> only_place(const std::string &body)
{
    const std::vector<meios::floating_root<double>> roots = roots_of(body);
    REQUIRE(roots.size() == 1);
    return roots.front().initial;
}

}

TEST_CASE("a free link arrives at its place in the world, with the pose as written beside it", "[sdf][floating_root]")
{
    const std::vector<meios::floating_root<double>> roots = roots_of("<pose>1 2 0 0 0 0</pose>\n" + link_text("base", "\n" + pose("0 0 1 0 0 90")));
    REQUIRE(roots.size() == 1);
    const meios::floating_root<double> &root = roots.front();
    CHECK(root.link == "base");
    CHECK(root.origin_loc.value().line == 2);
    check_at(root.initial, {1.0, 2.0, 1.0}, about_z(quarter));
    REQUIRE(root.authored);
    CHECK(root.authored->degrees);
    CHECK(root.authored->loc.line == 3);
    CHECK((root.authored->translation.x == 0.0 && root.authored->translation.y == 0.0 && root.authored->translation.z == 1.0));
    CHECK(std::get<meios::rpy<double>>(root.authored->rotation).yaw == 90.0);
}

TEST_CASE("a free link stands in one place, whether the model, the link or a frame is written there", "[sdf][floating_root]")
{
    const std::string place = "1 2 1 0 0 90";
    for(const std::string &text :
        {pose(place) + link_text("base"), link_text("base", pose(place)), link_text("base", pose("0 0 0 0 0 0", "mark")) + "<frame name=\"mark\">" + pose(place) + "</frame>"})
        check_at(only_place(text), {1.0, 2.0, 1.0}, about_z(quarter));
}

TEST_CASE("the pose of the link stands in its frame, and that one in the model", "[sdf][floating_root]")
{
    const std::string turned = pose("1 2 0 0 0 90");
    const std::string mark   = "<frame name=\"mark\">" + pose("1 0 0 0 0 90") + "</frame>";
    check_at(only_place(turned + link_text("base", pose("1 0 0 0 0 0"))), {1.0, 3.0, 0.0}, about_z(quarter));
    check_at(only_place(turned + link_text("base", pose("1 0 0 90 0 0", "mark")) + mark), {0.0, 3.0, 0.0}, {{{-1.0, 0.0, 0.0}, {0.0, 0.0, 1.0}, {0.0, 1.0, 0.0}}});
}

TEST_CASE("the numbers of a link pass on unchanged where nothing has to be composed", "[sdf][floating_root]")
{
    const std::vector<meios::floating_root<double>> bare = roots_of(link_text("base"));
    REQUIRE(bare.size() == 1);
    check_identity(bare.front().initial);
    CHECK_FALSE(bare.front().authored);
    const auto [shift, turn] = only_place(link_text("base", "<pose>0 0 0 0.1 0.2 0.3</pose>"));
    CHECK((shift.x == 0.0 && shift.y == 0.0 && shift.z == 0.0));
    CHECK((turn.roll == 0.1 && turn.pitch == 0.2 && turn.yaw == 0.3));
    const meios::rpy<double> converted = only_place(link_text("base", pose("0 0 0 10 20 180"))).rotation;
    CHECK(std::abs(converted.roll - std::numbers::pi / 18.0) < 1e-15);
    CHECK(std::abs(converted.pitch - std::numbers::pi / 9.0) < 1e-15);
    CHECK(std::abs(converted.yaw - std::numbers::pi) < 1e-15);
}

TEST_CASE("the free links arrive in document order, also where one is measured in a later one", "[sdf][floating_root]")
{
    const std::vector<meios::floating_root<double>> roots = roots_of("\n" + link_text("zeta", pose("1 0 0 0 0 0", "alpha")) + "\n" + link_text("alpha", pose("0 0 5 0 0 90")));
    REQUIRE(roots.size() == 2);
    CHECK((roots[0].link == "zeta" && roots[1].link == "alpha"));
    CHECK((roots[0].origin_loc.value().line == 2 && roots[1].origin_loc.value().line == 3));
    CHECK(roots[0].authored.value().relative_to == "alpha");
    check_at(roots[0].initial, {0.0, 1.0, 5.0}, about_z(quarter));
    check_at(roots[1].initial, {0.0, 0.0, 5.0}, about_z(quarter));
}

TEST_CASE("only a link that no joint holds is a floating root", "[sdf][floating_root]")
{
    using names             = std::vector<std::string>;
    const std::string links = link_text("base") + link_text("tip") + "<frame name=\"mark\"/>";
    CHECK(names_of(links) == names{"base", "tip"});
    CHECK(names_of(links + joint("elbow", "tip", "base")) == names{"tip"});
    CHECK(names_of(links + joint("elbow", "base", "tip") + joint("anchor", "world", "base")).empty());
    CHECK(names_of(links + joint("elbow", "base", "tip") + joint("anchor", "world", "base") + link_text("cart")) == names{"cart"});
}

TEST_CASE("a place that only the pose of the model takes too far for a number is refused at the link", "[sdf][floating_root]")
{
    check_refused(in_model(far_pose + link_text("base", "\n" + far_pose)), diagnostic_code::malformed_pose, "<link name='base'>");
    CHECK(only_place(link_text("base", far_pose)).translation.x == 1.5e308);
}

TEST_CASE("a refused document gives no floating root", "[sdf][floating_root]")
{
    for(const std::string &text :
        {in_model("<link name=\"a\"/><link name=\"b\"><kinematic>true</kinematic></link>"), in_link("<pose>x</pose>"),
         in_model("<link name=\"a\"/><link name=\"b\"/><joint name=\"j\" type=\"fixed\"><parent>a</parent><child>a</child></joint>"),
         in_model("<frame name=\"f\" attached_to=\"none\"/><link name=\"a\"/>"), in_sdf("<model name=\"arm\" canonical_link=\"none\"><link name=\"a\"/></model>")})
    {
        CAPTURE(text);
        const sdf_reading out = read_sdf(text);
        CHECK(out.records.size() == 1);
        CHECK(out.errors == 1);
        CHECK(out.sink.floating_roots.empty());
        CHECK(out.sink.calls.empty());
    }
}
