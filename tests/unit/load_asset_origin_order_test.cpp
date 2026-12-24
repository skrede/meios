#include "xacro_include_tree.h"
#include "load_asset_origin_fixture.h"

#include <meios/urdf.h>
#include <meios/xacro.h>
#include <meios/bundle.h>

#include <meios/io/source_stack.h>

#include <meios/diagnostic/log_sink.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <sstream>
#include <algorithm>

using include_tree::robot;
using include_tree::include;
using asset_origin_fixture::mesh;
using asset_origin_fixture::link_of;
using asset_origin_fixture::mesh_of;
using asset_origin_fixture::load_top;
using asset_origin_fixture::joined_to;
using asset_origin_fixture::under_root;
using asset_origin_fixture::load_outcome;

namespace
{

const std::string seen = "<material name=\"skin\"><texture filename=\"meshes/m.stl\"/></material>";

std::string material_texture(const include_tree::tree &held, const load_outcome &loaded, const std::string &name)
{
    if(!loaded)
        return "refused: " + loaded.error().message;
    const auto found = std::ranges::find(loaded->robot.materials, name, &meios::material<>::name);
    return found == loaded->robot.materials.end() ? "no material" : under_root(held, found->resolved_texture);
}

std::string flat_text(const load_outcome &loaded)
{
    meios::log_sink silent;
    std::ostringstream flat;
    REQUIRE(meios::flatten(loaded->robot, flat, silent).status == meios::emit_status::ok);
    return flat.str();
}

std::string plugin(const std::string &filename)
{
    return "<gazebo><plugin name=\"p\" filename=\"" + filename + "\"/></gazebo>";
}

const std::string noisy_part = "<!-- <mesh filename=\"meshes/no.stl\"/> -->" + plugin("liba.so") + "<v:thing xmlns:v=\"urn:v\" filename=\"x\"><v:thing filename=\"y\"/></v:thing>"
                             + link_of("a", mesh("meshes/a&amp;b&apos;s.stl")) + "<!-- filename=\"z\" -->";

const std::string flattened = R"(<?xml version="1.0"?>
<robot name="probe" xmlns:ns0="urn:v">
  <link name="a">
    <visual>
      <origin xyz="0.0 0.0 0.0" rpy="0.0 0.0 0.0" />
      <geometry>
        <mesh filename="meshes/a&amp;b's.stl" scale="1.0 1.0 1.0" />
      </geometry>
    </visual>
  </link>
  <gazebo>
    <plugin name="p" filename="liba.so" />
  </gazebo>
  <ns0:thing filename="x">
    <ns0:thing filename="y" />
  </ns0:thing>
</robot>
)";

}

TEST_CASE("a texture resolves beside the file it is written in", "[urdf][load][texture][xacro]")
{
    const include_tree::tree held;
    for(const std::string at : {"", "lib/", "parts/"})
        held.write(at + "meshes/m.stl", at);
    held.write("lib/macros.xacro", robot("<xacro:macro name=\"painted\"><link name=\"a\"><visual><geometry><box size=\"1 1 1\"/></geometry>" + seen + "</visual></link></xacro:macro>"));
    held.write("parts/part.xacro", robot(seen));

    CHECK(material_texture(held, load_top(held, include("lib/macros.xacro") + "<xacro:painted/>"), "skin") == "lib/meshes/m.stl");
    const std::string refers = "<link name=\"a\"><visual><geometry><box size=\"1 1 1\"/></geometry><material name=\"skin\"/></visual></link>";
    CHECK(material_texture(held, load_top(held, refers + include("parts/part.xacro")), "skin") == "parts/meshes/m.stl");
}

TEST_CASE("other elements carrying a filename, comments and entities do not shift the file of a mesh", "[urdf][load][mesh][xacro]")
{
    const include_tree::tree held;
    held.write("meshes/m.stl", "top");
    held.write("parts/meshes/m.stl", "part");
    held.write("parts/meshes/a&b's.stl", "part");
    held.write("parts/part.xacro", robot(noisy_part));

    const load_outcome loaded = load_top(held, plugin("libt.so") + link_of("t", mesh("meshes/m.stl")) + include("parts/part.xacro") + plugin("libu.so") + link_of("u", mesh("meshes/m.stl"))
                                                       + joined_to("t", "a") + joined_to("t", "u"));

    CHECK(mesh_of(held, loaded, "t") == "meshes/m.stl");
    CHECK(mesh_of(held, loaded, "a") == "parts/meshes/a&b's.stl");
    CHECK(mesh_of(held, loaded, "u") == "meshes/m.stl");
}

TEST_CASE("nothing of the writing file reaches the expanded text, an extension or a flattened document", "[urdf][load][flatten][xacro]")
{
    const include_tree::tree held;
    held.write("meshes/a&b's.stl", "top");
    held.write("parts/part.xacro", robot(noisy_part));
    const std::string top = robot(include("parts/part.xacro"));

    meios::log_sink silent;
    meios::source_stack sources;
    const include_tree::expansion_result expanded = include_tree::expand_text(top, held.root() / "top.xacro", sources, silent);
    REQUIRE(expanded.has_value());
    CHECK(expanded->document
          == "<?xml version=\"1.0\"?><robot name=\"probe\"><gazebo><plugin name=\"p\" filename=\"liba.so\"/></gazebo><v:thing xmlns:v=\"urn:v\" filename=\"x\"><v:thing filename=\"y\"/></v:thing>"
             "<link name=\"a\"><visual><geometry><mesh filename=\"meshes/a&amp;b's.stl\"/></geometry></visual></link></robot>");

    const load_outcome loaded = load_top(held, include("parts/part.xacro"));
    REQUIRE(loaded.has_value());
    REQUIRE(loaded->robot.extensions.size() == 2);
    const meios::extension_node &block = loaded->robot.extensions.front().children.front();
    REQUIRE(block.attributes.size() == 2);
    CHECK(block.attributes.back().value == "liba.so");
    CHECK(flat_text(loaded) == flattened);
}
