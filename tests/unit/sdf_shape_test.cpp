#include "sdf_tree.h"
#include "sdf_fixture.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>

using meios::diagnostic_code;

namespace
{

struct unmodeled
{
    std::string name;
    std::string text;
    std::string tree;
};

const std::vector<unmodeled> &unmodeled_shapes()
{
    static const std::vector<unmodeled> all = {
            {"capsule", "<capsule><radius>1</radius><length>2</length></capsule>", "capsule (radius \"1\") (length \"2\")"},
            {"cone", "<cone><radius>1</radius></cone>", "cone (radius \"1\")"},
            {"ellipsoid", "<ellipsoid><radii>1 1 1</radii></ellipsoid>", "ellipsoid (radii \"1 1 1\")"},
            {"empty", "<empty/>", "empty"},
            {"heightmap", "<heightmap><uri>model://hill/h.png</uri></heightmap>", "heightmap (uri \"model://hill/h.png\")"},
            {"image", "<image><uri>model://hill/i.png</uri></image>", "image (uri \"model://hill/i.png\")"},
            {"plane", "<plane><normal>0 0 1</normal></plane>", "plane (normal \"0 0 1\")"},
            {"polyline", "<polyline><height>1</height></polyline>", "polyline (height \"1\")"},
            {"submesh", "<mesh><uri>model://arm/a.stl</uri><submesh><name>lid</name></submesh></mesh>", "mesh (uri \"model://arm/a.stl\") (submesh (name \"lid\"))"},
    };
    return all;
}

std::string shaped(const std::string &kind, const std::string &name, const std::string &geometry)
{
    return '<' + kind + " name=\"" + name + "\">" + geometry + "</" + kind + '>';
}

std::string holding(const std::string &shapes, const std::string &attributes = {})
{
    return "<geometry" + attributes + '>' + shapes + "</geometry>";
}

std::size_t shapes_read(const sdf_reading &out)
{
    return out.sink.links.size() == 1 ? out.sink.links.front().visuals.size() + out.sink.links.front().collisions.size() : 0;
}

// The visual or collision begins on line 2 and its geometry on line 3.
void check_refused(const std::string &geometry, diagnostic_code code, const std::vector<std::string> &naming, std::int32_t line)
{
    for(const std::string kind : {"visual", "collision"})
        for(const meios::strictness strict : {meios::strictness::fail, meios::strictness::warn, meios::strictness::skip})
        {
            CAPTURE(kind, geometry);
            sdf_setup setup;
            setup.strict          = strict;
            const sdf_reading out = read_sdf(in_link("\n" + shaped(kind, "a", "\n" + geometry)), setup);
            CHECK(out.sink.calls.empty());
            CHECK(out.errors == 1);
            REQUIRE_FALSE(out.records.empty());
            CHECK(out.records.front().code == code);
            CHECK(out.records.front().loc.line == line);
            CHECK(out.records.front().message.find('<' + kind + " name='a'>") != std::string::npos);
            for(const std::string &name : naming)
                CHECK(out.records.front().message.find(name) != std::string::npos);
        }
}

}

TEST_CASE("a shape no record holds, or a part of a mesh, leaves its owner out and delivers it whole", "[sdf][shape]")
{
    for(const std::string kind : {"visual", "collision"})
        for(const unmodeled &one : unmodeled_shapes())
        {
            CAPTURE(kind, one.name);
            const sdf_reading out = read_sdf(in_link("\n" + shaped(kind, "a", "<pose>1 0 0 0 0 0</pose>" + holding(one.text))));
            REQUIRE(out.records.size() == 1);
            CHECK(coded(out, diagnostic_code::unsupported_element, '<' + kind + " name='a'>") == 1);
            CHECK(coded(out, diagnostic_code::unsupported_element, '<' + one.name + '>') == 1);
            CHECK(coded(out, diagnostic_code::unsupported_element, "is delivered as an extension") == 1);
            CHECK(out.errors == 0);
            CHECK(out.records.front().loc.line == 2);
            CHECK_FALSE(parsed_whole(out));
            CHECK(out.sink.calls == std::vector<std::string>{"robot arm", "link base", "extension " + kind, "finish"});
            CHECK(shapes_read(out) == 0);
            CHECK(placed(out) == std::vector<std::string>{kind + " @ link:base:0:"});
            CHECK(written(out.sink.extensions.front()) == kind + " name='a' (pose \"1 0 0 0 0 0\") (geometry (" + one.tree + "))");
        }
}

TEST_CASE("a shape left out takes no position from the ones that are read", "[sdf][shape]")
{
    const std::string box = "<box><size>1 1 1</size></box>";
    for(const std::string kind : {"visual", "collision"})
    {
        const sdf_reading out = read_sdf(in_link(shaped(kind, "a", holding(unmodeled_shapes().front().text, " sim:a='1'")) + shaped(kind, "b", holding(box, " sim:a='1'"))));
        CHECK(out.records.size() == 1);
        CHECK(shapes_read(out) == 1);
        REQUIRE(placed(out) == std::vector<std::string>{kind + " @ link:base:0:", "a @ " + kind + ":base:0:geometry"});
        CHECK(written(out.sink.extensions.front()) == kind + " name='a' (geometry {urn:sim}a='1' (capsule (radius \"1\") (length \"2\")))");
    }
}

TEST_CASE("two shapes in one geometry refuse and neither is taken", "[sdf][shape]")
{
    check_refused(holding("<box><size>1 1 1</size></box>\n<sphere><radius>1</radius></sphere>"), diagnostic_code::unsupported_construct, {"<box>", "<sphere>"}, 4);
    check_refused(holding("<capsule/>\n<box><size>1 1 1</size></box>"), diagnostic_code::unsupported_construct, {"<capsule>", "<box>"}, 4);
    check_refused(holding("<empty/>\n<plane/>"), diagnostic_code::unsupported_construct, {"<empty>", "<plane>"}, 4);
}

TEST_CASE("a visual or a collision without a shape refuses", "[sdf][shape]")
{
    check_refused("", diagnostic_code::missing_geometry, {"declares no <geometry>"}, 2);
    check_refused(holding(""), diagnostic_code::missing_geometry, {"declares no shape"}, 3);
    check_refused(holding("<boxx/>"), diagnostic_code::missing_geometry, {"declares no shape"}, 3);
    check_refused(holding("<sim:box/>"), diagnostic_code::missing_geometry, {"declares no shape"}, 3);

    const sdf_reading misspelled = read_sdf(in_link(shaped("visual", "a", holding("<boxx/>"))));
    CHECK(misspelled.records.size() == 2);
    CHECK(coded(misspelled, diagnostic_code::unknown_element, "<boxx>") == 1);
}

TEST_CASE("a shape written twice refuses as a repeat, read or not", "[sdf][shape]")
{
    for(const std::string one : {"<box><size>1 1 1</size></box>", "<capsule/>"})
    {
        const sdf_reading out = read_sdf(in_link(shaped("visual", "a", holding(one + one))));
        CHECK(coded(out, diagnostic_code::unsupported_construct, "is written twice") == 1);
        CHECK(out.errors == 1);
        CHECK(out.sink.calls.empty());
    }
}

TEST_CASE("what is left out keeps its name and is judged as delivered content", "[sdf][shape]")
{
    const std::string capsule = holding("<capsule/>");
    const sdf_reading twice   = read_sdf(in_link(shaped("visual", "a", capsule) + shaped("visual", "a", whole_geometry)));
    CHECK(coded(twice, diagnostic_code::duplicate_name, "'a'") == 1);
    CHECK(twice.sink.calls.empty());

    const sdf_reading unknown = read_sdf(in_link(shaped("collision", "a", holding("<capsule/><boxx/>") + "<surfce/>")));
    CHECK(unknown.records.size() == 3);
    CHECK(coded(unknown, diagnostic_code::unknown_element, "<boxx> under <geometry> is delivered as written") == 1);
    CHECK(coded(unknown, diagnostic_code::unknown_element, "<surfce> under <collision> is delivered as written") == 1);
    REQUIRE(unknown.sink.extensions.size() == 1);
    CHECK(written(unknown.sink.extensions.front()) == "collision name='a' (geometry (capsule) (boxx)) (surfce)");
}

TEST_CASE("a shape left out in a tree too deep to deliver is not said to be delivered", "[sdf][shape]")
{
    const sdf_reading out = read_sdf(in_link(shaped("visual", "a", holding("<capsule/>") + nested("sim:a", 200))));
    CHECK(coded(out, diagnostic_code::unsupported_element, "<capsule>") == 1);
    CHECK(coded(out, diagnostic_code::unsupported_element, "is delivered") == 0);
    CHECK(coded(out, diagnostic_code::foreign_element_dropped) == 1);
    CHECK(out.sink.extensions.empty());
}
