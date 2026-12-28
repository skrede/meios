#include "sdf_fixture.h"

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <string>
#include <vector>
#include <cstddef>

using meios::diagnostic_code;

namespace
{

constexpr meios::strictness settings[]             = {meios::strictness::fail, meios::strictness::warn, meios::strictness::skip};
constexpr std::array<const char *, 6> tensor_names = {"ixx", "ixy", "ixz", "iyy", "iyz", "izz"};

struct refused
{
    diagnostic_code code;
    std::string naming;
    std::string body;
};

const std::string mass_alone    = "<inertial><mass>2</mass></inertial>";
const std::string inertia_alone = "<inertial><inertia><ixx>1</ixx><ixy>0</ixy><ixz>0</ixz><iyy>1</iyy><iyz>0</iyz><izz>1</izz></inertia></inertial>";

// The whole inertial with one piece of it written otherwise.
std::string instead(const std::string &piece, const std::string &other)
{
    std::string text = whole_inertial;
    return text.replace(text.find(piece), piece.size(), other);
}

std::string component(const std::string &name)
{
    const std::size_t from = whole_inertial.find('<' + name + '>');
    const std::string end  = "</" + name + '>';
    return whole_inertial.substr(from, whole_inertial.find(end) + end.size() - from);
}

std::string weighing(const std::string &mass)
{
    return instead("<mass>1</mass>", "<mass>" + mass + "</mass>");
}

const std::vector<refused> &refused_inertials()
{
    static const std::vector<refused> all = {
            {diagnostic_code::missing_required_field, "<inertia>", mass_alone},
            {diagnostic_code::missing_required_field, "<mass>", inertia_alone},
            {diagnostic_code::missing_required_field, "<mass>", weighing(" ")},
            {diagnostic_code::invalid_mass, "refused", weighing("-1")},
            {diagnostic_code::invalid_inertia, "refused", instead("<izz>1</izz>", "<izz>3</izz>")},
            {diagnostic_code::invalid_inertia, "refused", instead("<ixx>1</ixx>", "<ixx>-1</ixx>")},
            {diagnostic_code::invalid_number, "mass", weighing("nan")},
            {diagnostic_code::invalid_number, "mass", weighing("inf")},
            {diagnostic_code::invalid_number, "mass", weighing("abc")},
            {diagnostic_code::invalid_number, "iyz", instead("<iyz>0</iyz>", "<iyz>0,1</iyz>")},
            {diagnostic_code::vector_arity, "mass", weighing("1 2")},
    };
    return all;
}

sdf_reading read_at(meios::strictness strict, const std::string &text)
{
    sdf_setup setup;
    setup.strict = strict;
    return read_sdf(text, setup);
}

std::array<double, 6> spread(const meios::inertia<double> &tensor)
{
    return {tensor.ixx, tensor.ixy, tensor.ixz, tensor.iyy, tensor.iyz, tensor.izz};
}

bool at_identity(const meios::transform<double> &place)
{
    return place.translation.x == 0.0 && place.translation.y == 0.0 && place.translation.z == 0.0 && place.rotation.roll == 0.0 && place.rotation.pitch == 0.0 &&
            place.rotation.yaw == 0.0;
}

}

TEST_CASE("an inertial arrives with the numbers of the document", "[sdf][link]")
{
    const std::string tensor = "<ixx>0.4</ixx><ixy>0.01</ixy><ixz>-0.02</ixz><iyy>0.5</iyy><iyz>0.03</iyz><izz>0.6</izz>";
    const sdf_reading out    = read_sdf(in_link("<inertial><inertia>" + tensor + "</inertia><mass>1.5</mass></inertial>"));
    CHECK(out.records.empty());
    REQUIRE(out.sink.links.size() == 1);
    CHECK_FALSE(out.sink.links.front().authored);
    REQUIRE(out.sink.links.front().body);
    const meios::inertial<double> &body = *out.sink.links.front().body;
    CHECK(body.mass == 1.5);
    CHECK(spread(body.tensor) == std::array<double, 6>{0.4, 0.01, -0.02, 0.5, 0.03, 0.6});
    CHECK(at_identity(body.origin));
    CHECK_FALSE(body.authored);
}

TEST_CASE("a link without an inertial has none and nothing is said", "[sdf][link]")
{
    const sdf_reading out = read_sdf(in_link(""));
    CHECK(out.records.empty());
    CHECK(out.claims == meios::all_claims);
    REQUIRE(out.sink.links.size() == 1);
    CHECK_FALSE(out.sink.links.front().body);
}

TEST_CASE("every part an inertial leaves out is named with its link", "[sdf][link]")
{
    const sdf_reading neither = read_sdf(in_link("\n<inertial/>"));
    CHECK(neither.records.size() == 2);
    CHECK(neither.sink.calls.empty());
    for(const char *part : {"<inertial> of <link name='base'> declares no <mass>", "<inertial> of <link name='base'> declares no <inertia>"})
        CHECK(coded(neither, diagnostic_code::missing_required_field, part) == 1);
    for(const meios::captured_diagnostic &one : neither.records)
        CHECK(one.loc.line == 2);
    CHECK(coded(read_sdf(in_link("<inertial><mass>1</mass><inertia/></inertial>")), diagnostic_code::missing_required_field, "<inertia> declares no <i") == 6);
}

TEST_CASE("a component of the tensor left out or blank refuses the document", "[sdf][link]")
{
    for(const std::string name : tensor_names)
        for(const std::string &other : {std::string(), '<' + name + "/>", '<' + name + "> </" + name + '>', '<' + name + "><!-- 0 --></" + name + '>'})
        {
            const std::string text = instead(component(name), other);
            CAPTURE(text);
            const sdf_reading out = read_sdf(in_link(text));
            CHECK(out.records.size() == 1);
            CHECK(coded(out, diagnostic_code::missing_required_field, "<inertia> declares no <" + name + '>') == 1);
            CHECK(out.sink.calls.empty());
        }
}

TEST_CASE("an inertial that is not whole and sound refuses at every setting", "[sdf][link]")
{
    for(const refused &one : refused_inertials())
        for(const meios::strictness strict : settings)
        {
            CAPTURE(one.body);
            const sdf_reading out = read_at(strict, in_link("\n" + one.body));
            CHECK(out.sink.calls.empty());
            CHECK(out.errors == 1);
            CHECK_FALSE(parsed_whole(out));
            REQUIRE(out.records.size() == 1);
            CHECK(coded(out, one.code, one.naming) == 1);
            CHECK(out.records.front().loc.line == 2);
            CHECK(out.records.front().message.find("dropped") == std::string::npos);
        }
}

TEST_CASE("every fault of every link is reported before the document is refused", "[sdf][link]")
{
    const std::string base = "<link name=\"base\">\n<inertial><mass>x</mass><inertia><ixx>y</ixx></inertia></inertial></link>";
    const sdf_reading out  = read_sdf(in_model(base + "<link name=\"tip\">\n" + mass_alone + "</link>"));
    CHECK(coded(out, diagnostic_code::invalid_number) == 2);
    CHECK(coded(out, diagnostic_code::missing_required_field, "<inertia> declares no <") == 5);
    CHECK(coded(out, diagnostic_code::missing_required_field, "<link name='tip'>") == 1);
    CHECK(out.records.size() == 8);
    CHECK(out.sink.calls.empty());
}

TEST_CASE("each link keeps the inertial written in it", "[sdf][link]")
{
    const sdf_reading out = read_sdf(in_model("<link name=\"a\">" + weighing("2") + "</link><link name=\"b\"/><link name=\"c\">" + weighing("3") + "</link>"));
    REQUIRE(out.sink.links.size() == 3);
    REQUIRE(out.sink.links[0].body);
    REQUIRE(out.sink.links[2].body);
    CHECK(out.sink.links[0].body->mass == 2.0);
    CHECK_FALSE(out.sink.links[1].body);
    CHECK(out.sink.links[2].body->mass == 3.0);
}
