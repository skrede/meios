#include "sdf_tree.h"
#include "sdf_fixture.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <optional>

using meios::diagnostic_code;

namespace
{

using values = std::vector<std::string>;

std::string shown(double value)
{
    return std::to_string(value);
}

std::string shown(const meios::vector3<double> &value)
{
    return shown(value.x) + ' ' + shown(value.y) + ' ' + shown(value.z);
}

template<typename Value>
void add(values &out, const std::string &name, const std::optional<Value> &value)
{
    if(value)
        out.push_back(name + ' ' + shown(*value));
}

// Every member that is set, and nothing about the others, so that comparing the whole list shows a value nobody wrote.
values set_in(const std::optional<meios::surface<double>> &from)
{
    values out;
    if(from && from->ode)
    {
        out.push_back("ode");
        add(out, "ode/mu", from->ode->mu);
        add(out, "ode/mu2", from->ode->mu2);
        add(out, "ode/fdir1", from->ode->fdir1);
        add(out, "ode/slip1", from->ode->slip1);
        add(out, "ode/slip2", from->ode->slip2);
    }
    if(from && from->bullet)
    {
        out.push_back("bullet");
        add(out, "bullet/friction", from->bullet->friction);
        add(out, "bullet/friction2", from->bullet->friction2);
        add(out, "bullet/fdir1", from->bullet->fdir1);
        add(out, "bullet/rolling_friction", from->bullet->rolling_friction);
    }
    return out;
}

std::string touched(const std::string &surface, const std::string &geometry = whole_geometry)
{
    return in_link("\n<collision name=\"hull\">" + geometry + surface + "</collision>");
}

std::string rubbed(const std::string &friction)
{
    return touched("<surface><friction>" + friction + "</friction></surface>");
}

std::optional<meios::surface<double>> only_surface(const sdf_reading &out)
{
    REQUIRE(out.sink.links.size() == 1);
    REQUIRE(out.sink.links.front().collisions.size() == 1);
    return out.sink.links.front().collisions.front().surf;
}

void check_quiet(const std::string &text, const values &expected)
{
    CAPTURE(text);
    const sdf_reading out = read_sdf(text);
    CHECK(out.records.empty());
    CHECK(out.claims == meios::all_claims);
    CHECK(out.sink.extensions.empty());
    CHECK(set_in(only_surface(out)) == expected);
}

struct member
{
    std::string engine;
    std::string name;
    std::string text;
    std::string value;
};

const std::vector<member> members = {
        {"ode", "mu", "0.9", "0.900000"},
        {"ode", "mu2", "0.8", "0.800000"},
        {"ode", "fdir1", "1 0 -2", "1.000000 0.000000 -2.000000"},
        {"ode", "slip1", "0.1", "0.100000"},
        {"ode", "slip2", "0.2", "0.200000"},
        {"bullet", "friction", "0.4", "0.400000"},
        {"bullet", "friction2", "0.3", "0.300000"},
        {"bullet", "fdir1", "0 1 0", "0.000000 1.000000 0.000000"},
        {"bullet", "rolling_friction", "0.05", "0.050000"},
};

std::string in_engine(const member &one, const std::string &text)
{
    return '<' + one.engine + "><" + one.name + '>' + text + "</" + one.name + "></" + one.engine + '>';
}

}

TEST_CASE("a friction value written alone is the only one set", "[sdf][surface]")
{
    for(const member &one : members)
        check_quiet(rubbed(in_engine(one, one.text)), {one.engine, one.engine + '/' + one.name + ' ' + one.value});
}

TEST_CASE("each engine keeps its own values", "[sdf][surface]")
{
    check_quiet(rubbed("<ode><mu>0.9</mu></ode><bullet><friction>0.4</friction></bullet>"), {"ode", "ode/mu 0.900000", "bullet", "bullet/friction 0.400000"});
    check_quiet(rubbed("<bullet><fdir1>0 0 1</fdir1></bullet><ode/>"), {"ode", "bullet", "bullet/fdir1 0.000000 0.000000 1.000000"});
}

TEST_CASE("an engine without values is there and empty, and none written is none", "[sdf][surface]")
{
    for(const char *engine : {"ode", "bullet"})
        check_quiet(rubbed('<' + std::string(engine) + "/>"), {engine});
    for(const char *surface : {"", "<surface/>", "<surface><friction/></surface>"})
    {
        check_quiet(touched(surface), {});
        CHECK_FALSE(only_surface(read_sdf(touched(surface))));
    }
}

TEST_CASE("a friction value is kept as declared, a default or a negative one too, and a blank one is none", "[sdf][surface]")
{
    check_quiet(rubbed("<ode><mu>1</mu></ode>"), {"ode", "ode/mu 1.000000"});
    check_quiet(rubbed("<ode><mu>-1</mu></ode>"), {"ode", "ode/mu -1.000000"});
    check_quiet(rubbed("<ode><fdir1>0 0 0</fdir1></ode>"), {"ode", "ode/fdir1 0.000000 0.000000 0.000000"});
    for(const member &one : members)
        check_quiet(rubbed(in_engine(one, " ")), {one.engine});
}

TEST_CASE("a friction value that cannot be read refuses at every setting", "[sdf][surface]")
{
    for(const member &one : members)
        for(const meios::strictness strict : {meios::strictness::fail, meios::strictness::warn, meios::strictness::skip})
        {
            sdf_setup setup;
            setup.strict            = strict;
            const std::string ahead = one.name == "fdir1" ? "1 0 " : "";
            for(const std::string &text : {ahead + "x", ahead + "nan", std::string("1 0")})
            {
                CAPTURE(one.engine, one.name, text);
                const sdf_reading out = read_sdf(rubbed(in_engine(one, text)), setup);
                CHECK((out.sink.calls.empty() && out.records.size() == 1));
                CHECK(coded(out, text == "1 0" ? diagnostic_code::vector_arity : diagnostic_code::invalid_number, one.name) == 1);
            }
        }
}

TEST_CASE("every fault of a collision is named", "[sdf][surface]")
{
    const std::string pose     = "<pose>1 0 0 0 0 0</pose>";
    const std::string friction = "<surface><friction><ode><mu>x</mu><fdir1>1 0</fdir1></ode><bullet><friction>y</friction></bullet></friction></surface>";
    const sdf_reading out      = read_sdf(touched(pose + friction, "<geometry><box/></geometry>"));
    CHECK(out.sink.calls.empty());
    CHECK(out.records.size() == 5);
    CHECK(coded(out, diagnostic_code::unsupported_construct, "<pose>") == 1);
    CHECK(coded(out, diagnostic_code::missing_required_field, "<size>") == 1);
    CHECK(coded(out, diagnostic_code::invalid_number, "mu") == 1);
    CHECK(coded(out, diagnostic_code::vector_arity, "fdir1") == 1);
    CHECK(coded(out, diagnostic_code::invalid_number, "friction") == 1);
}

TEST_CASE("what a surface says beside friction is named once and delivered", "[sdf][surface]")
{
    const std::string torsional = "<torsional><coefficient>0.5</coefficient></torsional>";
    const sdf_reading twisted   = read_sdf(rubbed(torsional + "<ode><mu>0.9</mu></ode>"));
    CHECK(set_in(only_surface(twisted)) == values{"ode", "ode/mu 0.900000"});
    CHECK(placed(twisted) == values{"torsional @ collision:base:0:surface/friction"});
    const std::string bounce  = "<bounce><restitution_coefficient>0.5</restitution_coefficient></bounce>";
    const sdf_reading bounced = read_sdf(touched("<surface>" + bounce + "<contact/><soft_contact/></surface>"));
    CHECK_FALSE(only_surface(bounced));
    CHECK(placed(bounced) == values{"bounce @ collision:base:0:surface"});
    for(const sdf_reading &out : {twisted, bounced})
        CHECK((out.records.size() == 1 && coded(out, diagnostic_code::unsupported_element) == 1));
}

TEST_CASE("the surface of a collision left out is delivered in its tree alone", "[sdf][surface]")
{
    const std::string surface = "<surface><bounce><restitution_coefficient>0.5</restitution_coefficient></bounce><friction><ode><mu>x</mu></ode></friction></surface>";
    const sdf_reading out     = read_sdf(touched(surface, "<geometry><capsule/></geometry>"));
    CHECK(out.records.size() == 1);
    CHECK(coded(out, diagnostic_code::unsupported_element, "<capsule>") == 1);
    REQUIRE(out.sink.links.size() == 1);
    CHECK(out.sink.links.front().collisions.empty());
    REQUIRE(placed(out) == values{"collision @ link:base:0:"});
    CHECK(written(out.sink.extensions.front()) == "collision name='hull' (geometry (capsule)) (surface (bounce (restitution_coefficient \"0.5\")) (friction (ode (mu \"x\"))))");
}
