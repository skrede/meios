#include "sdf_tree.h"
#include "sdf_fixture.h"

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <string>
#include <vector>
#include <variant>

using meios::diagnostic_code;

namespace
{

const std::string box      = "<box><size>1 2 3</size></box>";
const std::string sphere   = "<sphere><radius>0.25</radius></sphere>";
const std::string cylinder = "<cylinder><length>0.5</length><radius>0.125</radius></cylinder>";

struct refused
{
    diagnostic_code code;
    std::vector<std::string> naming;
    std::string shape;
};

// Each names every fault it holds.
const std::vector<refused> &refused_shapes()
{
    static const std::vector<refused> all = {
            {diagnostic_code::missing_required_field, {"<box> declares no <size>"}, "<box/>"},
            {diagnostic_code::missing_required_field, {"<box> declares no <size>"}, "<box><size/></box>"},
            {diagnostic_code::missing_required_field, {"<sphere> declares no <radius>"}, "<sphere/>"},
            {diagnostic_code::missing_required_field, {"<sphere> declares no <radius>"}, "<sphere><radius> </radius></sphere>"},
            {diagnostic_code::missing_required_field, {"<cylinder> declares no <length>"}, "<cylinder><radius>1</radius></cylinder>"},
            {diagnostic_code::missing_required_field, {"<cylinder> declares no <radius>"}, "<cylinder><length>1</length></cylinder>"},
            {diagnostic_code::missing_required_field, {"<cylinder> declares no <radius>", "<cylinder> declares no <length>"}, "<cylinder/>"},
            {diagnostic_code::vector_arity, {"size"}, "<box><size>1 2</size></box>"},
            {diagnostic_code::invalid_number, {"size"}, "<box><size>1 2 inf</size></box>"},
            {diagnostic_code::invalid_number, {"size"}, "<box><size>1 2<sim:note/>3 4</size></box>"},
            {diagnostic_code::invalid_number, {"radius"}, "<sphere><radius>x</radius></sphere>"},
            {diagnostic_code::invalid_number, {"radius", "length"}, "<cylinder><radius>x</radius><length>y</length></cylinder>"},
    };
    return all;
}

std::string shaped(const std::string &kind, const std::string &name, const std::string &shape)
{
    return '<' + kind + " name=\"" + name + "\"><geometry>" + shape + "</geometry></" + kind + '>';
}

std::string spelled(const meios::vector3<double> &of)
{
    return std::to_string(of.x) + ' ' + std::to_string(of.y) + ' ' + std::to_string(of.z);
}

struct spelled_shape
{
    std::string operator()(const meios::mesh<double> &one) const
    {
        return "mesh " + one.filename + " scale " + spelled(one.scale);
    }

    std::string operator()(const meios::box<double> &one) const
    {
        return "box " + spelled(one.size);
    }

    std::string operator()(const meios::sphere<double> &one) const
    {
        return "sphere " + std::to_string(one.radius);
    }

    std::string operator()(const meios::cylinder<double> &one) const
    {
        return "cylinder " + std::to_string(one.radius) + " by " + std::to_string(one.length);
    }
};

// Only parts at the identity without an authored pose are spelled as a shape alone.
template<typename Part>
std::vector<std::string> shapes_of(const std::vector<Part> &parts)
{
    std::vector<std::string> out;
    for(const Part &one : parts)
    {
        const meios::transform<double> &at = one.origin;
        const std::array<double, 6> place  = {at.translation.x, at.translation.y, at.translation.z, at.rotation.roll, at.rotation.pitch, at.rotation.yaw};
        const bool plain                   = place == std::array<double, 6>{} && !one.authored;
        out.push_back((plain ? "" : "placed ") + std::visit(spelled_shape(), one.geom.shape));
    }
    return out;
}

const std::vector<std::string> three_shapes = {"box 1.000000 2.000000 3.000000", "sphere 0.250000", "cylinder 0.125000 by 0.500000"};

}

TEST_CASE("visuals and collisions arrive in document order with the numbers of the document", "[sdf][geometry]")
{
    const std::string visuals    = shaped("visual", "a", box) + shaped("visual", "b", sphere) + shaped("visual", "c", cylinder);
    const std::string collisions = shaped("collision", "a", cylinder) + shaped("collision", "b", box) + shaped("collision", "c", sphere);
    const sdf_reading out        = read_sdf(in_link(visuals + collisions));
    CHECK(out.records.empty());
    CHECK(out.claims == meios::all_claims);
    REQUIRE(out.sink.links.size() == 1);
    CHECK(shapes_of(out.sink.links.front().visuals) == three_shapes);
    CHECK(shapes_of(out.sink.links.front().collisions) == std::vector<std::string>{three_shapes[2], three_shapes[0], three_shapes[1]});
}

TEST_CASE("each link keeps the shapes written in it", "[sdf][geometry]")
{
    const sdf_reading out =
            read_sdf(in_model("<link name=\"a\">" + shaped("visual", "v", box) + "</link><link name=\"b\"/><link name=\"c\">" + shaped("visual", "v", sphere) + "</link>"));
    REQUIRE(out.sink.links.size() == 3);
    CHECK(shapes_of(out.sink.links[0].visuals) == std::vector<std::string>{three_shapes[0]});
    CHECK(out.sink.links[1].visuals.empty());
    CHECK(shapes_of(out.sink.links[2].visuals) == std::vector<std::string>{three_shapes[1]});
}

TEST_CASE("a size is taken as written, below zero too", "[sdf][geometry]")
{
    const sdf_reading out = read_sdf(in_link(shaped("collision", "a", "<box><size>0 -1 2</size></box>")));
    CHECK(out.records.empty());
    REQUIRE(out.sink.links.size() == 1);
    CHECK(shapes_of(out.sink.links.front().collisions) == std::vector<std::string>{"box 0.000000 -1.000000 2.000000"});
}

TEST_CASE("a shape with a value missing or unreadable refuses at every setting and names each", "[sdf][geometry]")
{
    for(const std::string kind : {"visual", "collision"})
        for(const refused &one : refused_shapes())
            for(const meios::strictness strict : {meios::strictness::fail, meios::strictness::warn, meios::strictness::skip})
            {
                CAPTURE(kind, one.shape);
                sdf_setup setup;
                setup.strict          = strict;
                const sdf_reading out = read_sdf(in_link("\n" + shaped(kind, "a", one.shape)), setup);
                CHECK(out.sink.calls.empty());
                CHECK(out.errors == one.naming.size());
                CHECK(out.records.size() == one.naming.size());
                for(const std::string &naming : one.naming)
                    CHECK(coded(out, one.code, naming) == 1);
            }
}

TEST_CASE("a link with content of every kind arrives whole, each piece once", "[sdf][geometry]")
{
    const std::string shapes = shaped("visual", "shell", box) + shaped("visual", "pill", "<capsule><radius>2</radius></capsule>") + shaped("visual", "lid", sphere) +
            shaped("collision", "hull", cylinder) + shaped("collision", "knob", sphere);
    const sdf_reading out = read_sdf(in_model("<link name=\"base\" sim:tag=\"1\">" + whole_inertial + shapes + "<sensor name=\"imu0\" type=\"imu\"/></link>"));
    CHECK(out.sink.calls == std::vector<std::string>{"robot arm", "link base", "extension tag", "extension visual", "extension sensor", "finish"});
    REQUIRE(out.sink.links.size() == 1);
    const meios::link<double> &base = out.sink.links.front();
    REQUIRE(base.body);
    CHECK(base.body->mass == 1.0);
    CHECK(shapes_of(base.visuals) == std::vector<std::string>{three_shapes[0], three_shapes[1]});
    CHECK(shapes_of(base.collisions) == std::vector<std::string>{three_shapes[2], three_shapes[1]});
    CHECK(placed(out) == std::vector<std::string>{"tag @ link:base:0:", "visual @ link:base:0:", "sensor @ link:base:0:"});
    REQUIRE(out.sink.extensions.size() == 3);
    CHECK(written(out.sink.extensions[1]) == "visual name='pill' (geometry (capsule (radius \"2\")))");
    REQUIRE(out.records.size() == 1);
    CHECK(coded(out, diagnostic_code::unsupported_element, "<capsule>") == 1);
    CHECK(out.claims == (meios::all_claims & ~meios::completeness::parsed));
}
