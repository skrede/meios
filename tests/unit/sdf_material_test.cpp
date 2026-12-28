#include "sdf_tree.h"
#include "sdf_fixture.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

using meios::diagnostic_code;

namespace
{

using values = std::vector<std::string>;

std::string painted(const std::string &body, const std::string &geometry = whole_geometry)
{
    return in_link("\n<visual name=\"shell\">" + geometry + body + "</visual>");
}

std::string diffuse(const std::string &color)
{
    return painted("<material><diffuse>" + color + "</diffuse></material>");
}

const meios::visual<double> &only_visual(const sdf_reading &out)
{
    REQUIRE(out.sink.links.size() == 1);
    REQUIRE(out.sink.links.front().visuals.size() == 1);
    return out.sink.links.front().visuals.front();
}

// The color of a material that holds nothing else.
std::string color_of(const sdf_reading &out)
{
    const meios::visual<double> &shell = only_visual(out);
    CHECK_FALSE(shell.material_ref);
    if(!shell.material_inline)
        return "none";
    const meios::material<double> &paint = *shell.material_inline;
    CHECK(paint.name.empty());
    CHECK_FALSE(paint.texture);
    CHECK_FALSE(paint.resolved_texture);
    REQUIRE(paint.color);
    return std::to_string(paint.color->r) + ' ' + std::to_string(paint.color->g) + ' ' + std::to_string(paint.color->b) + ' ' + std::to_string(paint.color->a);
}

void check_quiet(const std::string &text, const std::string &color)
{
    CAPTURE(text);
    const sdf_reading out = read_sdf(text);
    CHECK(out.records.empty());
    CHECK(out.claims == meios::all_claims);
    CHECK(out.sink.calls == values{"robot arm", "link base", "finish"});
    CHECK(color_of(out) == color);
}

}

TEST_CASE("a diffuse color arrives on its visual as written", "[sdf][material]")
{
    check_quiet(diffuse("0.1 0.2 0.3 0.4"), "0.100000 0.200000 0.300000 0.400000");
    check_quiet(diffuse("2 0 -1 1"), "2.000000 0.000000 -1.000000 1.000000");
    check_quiet(diffuse("0 0 0 1"), "0.000000 0.000000 0.000000 1.000000");
    check_quiet(diffuse("0.1 0.2 0.3"), "0.100000 0.200000 0.300000 1.000000");
}

TEST_CASE("a visual without a written color has none", "[sdf][material]")
{
    for(const char *body : {"", "<material/>", "<material><diffuse/></material>", "<material><diffuse> </diffuse></material>"})
        check_quiet(painted(body), "none");
}

TEST_CASE("each visual keeps its own color", "[sdf][material]")
{
    const std::string red  = "<visual name=\"a\">" + whole_geometry + "<material><diffuse>1 0 0 1</diffuse></material></visual>";
    const std::string bare = "<visual name=\"b\">" + whole_geometry + "</visual>";
    const sdf_reading out  = read_sdf(in_link(red + bare));
    REQUIRE(out.sink.links.size() == 1);
    REQUIRE(out.sink.links.front().visuals.size() == 2);
    CHECK(out.sink.links.front().visuals[0].material_inline);
    CHECK_FALSE(out.sink.links.front().visuals[1].material_inline);
}

TEST_CASE("a color that cannot be read refuses at every setting", "[sdf][material]")
{
    for(const meios::strictness strict : {meios::strictness::fail, meios::strictness::warn, meios::strictness::skip})
    {
        sdf_setup setup;
        setup.strict = strict;
        for(const char *color : {"1", "red", "1 0", "1 0 0 1 0"})
        {
            CAPTURE(color);
            const sdf_reading out = read_sdf(diffuse(color), setup);
            CHECK((out.sink.calls.empty() && out.records.size() == 1));
            CHECK(coded(out, diagnostic_code::vector_arity, "diffuse") == 1);
        }
        for(const char *color : {"red 0 0", "1 0 0 x", "1 0 inf 1", "1 0<sim:a/>0 1"})
        {
            CAPTURE(color);
            const sdf_reading out = read_sdf(diffuse(color), setup);
            CHECK((out.sink.calls.empty() && out.records.size() == 1));
            CHECK(coded(out, diagnostic_code::invalid_number, "diffuse") == 1);
        }
    }
}

TEST_CASE("a fault of the color is named beside one of the shape", "[sdf][material]")
{
    const sdf_reading out = read_sdf(painted("<material><diffuse>1 0</diffuse></material>", "<geometry><sphere/></geometry>"));
    CHECK(out.records.size() == 2);
    CHECK(coded(out, diagnostic_code::vector_arity, "diffuse") == 1);
    CHECK(coded(out, diagnostic_code::missing_required_field, "<radius>") == 1);
}

TEST_CASE("the rest of a material is named once and delivered unless it writes a default", "[sdf][material]")
{
    const std::string color = "<diffuse>1 0 0 1</diffuse>";
    const sdf_reading lit   = read_sdf(painted("<material><ambient>1 0 0 1</ambient>" + color + "</material>"));
    CHECK(color_of(lit) == "1.000000 0.000000 0.000000 1.000000");
    CHECK(lit.records.size() == 1);
    CHECK(coded(lit, diagnostic_code::unsupported_element, "<ambient>") == 1);
    CHECK(placed(lit) == values{"ambient @ visual:base:0:material"});
    check_quiet(painted("<material><ambient>0 0 0 1</ambient>" + color + "</material>"), "1.000000 0.000000 0.000000 1.000000");
}

TEST_CASE("the material of a visual left out is delivered in its tree alone", "[sdf][material]")
{
    const std::string paint = "<material><ambient>1 0 0 1</ambient><diffuse>red</diffuse></material>";
    const sdf_reading out   = read_sdf(painted(paint, "<geometry><capsule/></geometry>"));
    CHECK(out.records.size() == 1);
    CHECK(coded(out, diagnostic_code::unsupported_element, "<capsule>") == 1);
    REQUIRE(out.sink.links.size() == 1);
    CHECK(out.sink.links.front().visuals.empty());
    REQUIRE(placed(out) == values{"visual @ link:base:0:"});
    CHECK(written(out.sink.extensions.front()) == "visual name='shell' (geometry (capsule)) (material (ambient \"1 0 0 1\") (diffuse \"red\"))");
}
