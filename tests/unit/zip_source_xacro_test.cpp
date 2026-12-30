#include "xacro_include_tree.h"
#include "zip_source_fixture.h"
#include "load_asset_places_fixture.h"
#include "load_served_document_fixture.h"

#include <meios/urdf.h>

#include <meios/source_zip/zip_errc.h>

#include <meios/io/served_reference.h>

#include <meios/diagnostic/missing_asset.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <algorithm>

using zip_source_fixture::entry;
using zip_source_fixture::opened;
using zip_source_fixture::flipped;
using zip_source_fixture::archived;
using asset_origin_fixture::mesh;
using asset_origin_fixture::link_of;
using asset_places_fixture::attempt;
using served_document_fixture::layered;
using served_document_fixture::mesh_bytes;

namespace
{

const meios::served_reference document{"arm", "urdf/arm.xacro"};

std::string revolute(const std::string &upper)
{
    return "<joint name=\"turn\" type=\"revolute\"><parent link=\"base\"/><child link=\"tool\"/><axis xyz=\"0 0 1\"/><limit lower=\"-1\" upper=\"" + upper +
            "\" effort=\"5\" velocity=\"2\"/></joint>";
}

#ifdef MEIOS_HAS_YAML
const std::string top   = "<xacro:property name=\"turning\" value=\"${xacro.load_yaml('$(find arm)/config/limits.yaml')}\"/>"
                          "<xacro:property name=\"beside\" value=\"${xacro.load_yaml('../config/limits.yaml')}\"/>";
const std::string limit = "${turning['upper'] + beside['upper']}";
#else
const std::string top;
const std::string limit = "3";
#endif

const std::vector<entry> description{{"arm/urdf/arm.xacro",
                                      include_tree::robot(top + include_tree::include("$(find arm)/urdf/links.xacro") + include_tree::include("parts/tool.xacro") +
                                                          include_tree::include("package://arm/urdf/joints.xacro"))},
                                     {"arm/urdf/links.xacro",
                                      include_tree::robot(link_of("base", mesh("$(find arm)/meshes/base.stl")) + link_of("far", mesh("$(find arm)/../hand/meshes/palm.stl")) +
                                                          asset_origin_fixture::joined_to("base", "far"))},
                                     {"arm/urdf/joints.xacro", include_tree::robot(revolute(limit))},
                                     {"arm/urdf/parts/tool.xacro", include_tree::robot(link_of("tool", mesh("../../meshes/tool.stl")))},
                                     {"arm/config/limits.yaml", "upper: 1.5\n"},
                                     {"arm/meshes/base.stl", "base mesh"},
                                     {"arm/meshes/tool.stl", "tool mesh"},
                                     {"hand/meshes/palm.stl", "palm mesh"}};

std::vector<entry> replaced(std::vector<entry> entries, const std::string &name, const std::string &bytes)
{
    for(entry &one : entries)
        if(one.name == name)
            one.bytes = bytes;
    return entries;
}

void same_joint(const meios::joint<> &zipped, const meios::joint<> &plain)
{
    CHECK(zipped.name == plain.name);
    CHECK(zipped.kind == plain.kind);
    CHECK(zipped.parent == plain.parent);
    CHECK(zipped.child == plain.child);
    REQUIRE(zipped.limits.has_value() == plain.limits.has_value());
    if(!plain.limits)
        return;
    CHECK(zipped.limits->lower == plain.limits->lower);
    CHECK(zipped.limits->upper == plain.limits->upper);
    CHECK(zipped.limits->effort == plain.limits->effort);
    CHECK(zipped.limits->velocity == plain.limits->velocity);
}

void same_model(const attempt &zipped, const attempt &plain)
{
    REQUIRE(plain.loaded.has_value());
    REQUIRE(zipped.loaded.has_value());
    CHECK(zipped.records.size() == plain.records.size());
    REQUIRE(zipped.loaded->robot.links.size() == plain.loaded->robot.links.size());
    for(std::size_t at = 0; at < plain.loaded->robot.links.size(); ++at)
        CHECK(zipped.loaded->robot.links[at].name == plain.loaded->robot.links[at].name);
    REQUIRE(zipped.loaded->robot.joints.size() == plain.loaded->robot.joints.size());
    for(std::size_t at = 0; at < plain.loaded->robot.joints.size(); ++at)
        same_joint(zipped.loaded->robot.joints[at], plain.loaded->robot.joints[at]);
}

meios::urdf_load_options strict()
{
    meios::urdf_load_options opts;
    opts.on_missing = meios::missing_asset::fail;
    return opts;
}

}

TEST_CASE("a xacro description loads out of a zip as out of the directory it was zipped from", "[io][zip][xacro]")
{
    const include_tree::tree held;
    for(const entry &one : description)
        held.write("ws/" + one.name, one.bytes);
    layered directory;
    directory.directory(held.root() / "ws");
    layered zip;
    zip.source(opened(held, description, zip.log()));

    const attempt plain  = directory.load(document, strict());
    const attempt zipped = zip.load(document, strict());
    same_model(zipped, plain);
    for(const std::string link : {"base", "tool", "far"})
    {
        CHECK(mesh_bytes(plain, link) == (link == "far" ? "palm" : link) + " mesh");
        CHECK(mesh_bytes(zipped, link) == mesh_bytes(plain, link));
    }
    const auto turn = std::ranges::find(zipped.loaded->robot.joints, "turn", &meios::joint<>::name);
    REQUIRE(turn != zipped.loaded->robot.joints.end());
    CHECK(turn->limits.value().upper == 3.0);
}

TEST_CASE("a damaged package reached by a path and not by its name refuses the load", "[io][zip][xacro]")
{
    std::vector<std::string> bodies{link_of("a", mesh("$(find arm)/../hand/meshes/palm.stl")),
                                    link_of("a", mesh("../../hand/meshes/palm.stl")),
                                    include_tree::include("$(find arm)/../hand/part.xacro"),
                                    include_tree::include("../../hand/part.xacro"),
                                    include_tree::include("../../hand/*.xacro"),
                                    "<xacro:include filename=\"$(find arm)/../hand/part.xacro\" optional=\"true\"/><link name=\"a\"/>",
                                    "<xacro:include filename=\"../../hand/part.xacro\" optional=\"true\"/><link name=\"a\"/>"};
#ifdef MEIOS_HAS_YAML
    bodies.push_back("<link name=\"${xacro.load_yaml('../../hand/name.yaml')['name']}\"/>");
#endif
    for(const std::string &body : bodies)
    {
        CAPTURE(body);
        const include_tree::tree held;
        const std::vector<entry> entries = replaced(description, "arm/urdf/arm.xacro", include_tree::robot(body));
        layered stack;
        stack.source(zip_source_fixture::opened_at(held.write("robot.zip", flipped(archived(entries), "hand/meshes/palm.stl")), stack.log()));
        CHECK(zip_source_fixture::blames(stack.load(document), meios::zip_errc::damaged_package));
    }
}
