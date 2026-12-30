#include "xacro_include_tree.h"
#include "urdf_extension_probe.h"

#include <meios/io.h>
#include <meios/urdf.h>
#include <meios/model.h>
#include <meios/bundle.h>

#include <meios/diagnostic/capturing_log_sink.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <sstream>
#include <algorithm>
#include <filesystem>

namespace
{

const std::string document = R"(<?xml version="1.0"?>
<robot name="rob" xmlns:sim="urn:sim">
  <gazebo><plugin name="ctl" filename="libctl.so"><rate>50</rate></plugin></gazebo>
  <link name="base_link">
    <inertial>
      <mass value="1" sim:source="cad"><sim:cad xmlns="urn:cad"><part xml:lang="en" sim:rev="2">bracket<bolt size="4"/></part></sim:cad></mass>
      <inertia ixx="1" ixy="0" ixz="0" iyy="1" iyz="0" izz="1"/>
    </inertial>
    <visual><geometry><mesh filename="package://pkg/meshes/base.stl"><sim:lod level="2"/></mesh></geometry></visual>
    <sim:tag>first</sim:tag>
    <gazebo><mu1>0.2</mu1></gazebo>
    <sim:tag>second</sim:tag>
  </link>
  <link name="tool"/>
  <joint name="j1" type="fixed"><parent link="base_link"/><child link="tool"/><gazebo><stiff/></gazebo></joint>
  <gazebo reference="base_link"><uri>package://pkg/meshes/m.dae</uri></gazebo>
  <transmission name="t1"/>
</robot>
)";

const std::vector<std::string> delivered = {
        R"(inertial:base_link:0:mass attribute {urn:sim}source [cad])",
        R"(inertial:base_link:0:mass element {urn:sim}cad [] ({urn:cad}part {http://www.w3.org/XML/1998/namespace}lang="en" {urn:sim}rev="2" [bracket] ({urn:cad}bolt {}size="4" [])))",
        R"(joint:j1:0: element {}gazebo [] ({}stiff []))",
        R"(link:base_link:0: element {urn:sim}tag [first])",
        R"(link:base_link:0: element {}gazebo [] ({}mu1 [0.2]))",
        R"(link:base_link:0: element {urn:sim}tag [second])",
        R"(robot::0: element {}gazebo [] ({}plugin {}name="ctl" {}filename="libctl.so" [] ({}rate [50])))",
        R"(robot::0: element {}gazebo {}reference="base_link" [] ({}uri [package://pkg/meshes/m.dae]))",
        R"(robot::0: element {}transmission {}name="t1" [])",
        R"(visual:base_link:0:geometry/mesh element {urn:sim}lod {}level="2" [])"};

template<typename Node>
std::string content(const Node &at)
{
    std::string out = "{" + at.ns + "}" + at.local;
    for(const meios::extension_attribute &one : at.attributes)
        out += " {" + one.ns + "}" + one.local + "=\"" + one.value + '"';
    out += " [" + at.text + "]";
    for(const meios::extension_node &child : at.children)
        out += " (" + content(child) + ")";
    return out;
}

std::string anchored(const meios::extension &item)
{
    return std::string(spelled(item.anchor.owner)) + ':' + item.anchor.name + ':' + std::to_string(item.anchor.index) + ':' + item.anchor.path;
}

// Order is kept within one anchor only, since the writer moves robot-level content behind the standard elements.
std::vector<std::string> by_anchor(std::vector<meios::extension> items)
{
    std::ranges::stable_sort(items, {}, anchored);
    std::vector<std::string> out;
    for(const meios::extension &item : items)
        out.push_back(anchored(item) + (item.kind == meios::extension_kind::element ? " element " : " attribute ") + content(item));
    return out;
}

struct packages
{
    packages()
            : held()
            , silent()
            , log(silent)
            , sources(meios::directory_source{held.root(), log})
    {
        held.write("pkg/meshes/base.stl", "MESH");
        held.write("pkg/meshes/m.dae", "MESH");
    }

    meios::model<double> load(const std::filesystem::path &path)
    {
        const meios::expected<meios::load_result, meios::load_error> loaded = meios::load_urdf(path, meios::urdf_load_options{}, sources, log);
        REQUIRE(loaded.has_value());
        CHECK(loaded->diagnostics.empty());
        return loaded->robot;
    }

    include_tree::tree held;
    meios::log_sink silent;
    meios::capturing_log_sink log;
    meios::source_stack sources;
};

}

TEST_CASE("a document's extensions survive a load, a flatten and a second load", "[bundle][extension]")
{
    packages world;
    const meios::model<double> first = world.load(world.held.write("rob.urdf", document));
    REQUIRE(by_anchor(first.extensions) == delivered);

    std::ostringstream flat;
    REQUIRE(meios::flatten(first, flat, world.log).status == meios::emit_status::ok);
    CHECK(flat.str().find("<robot name=\"rob\" xmlns:ns0=\"urn:sim\" xmlns:ns1=\"urn:cad\">") != std::string::npos);
    CHECK(flat.str().find("xmlns=") == std::string::npos);
    CHECK(by_anchor(world.load(world.held.write("flat.urdf", flat.str())).extensions) == delivered);
}

TEST_CASE("a folder bundle keeps every extension and leaves the assets they name alone", "[bundle][extension]")
{
    packages world;
    const meios::model<double> first = world.load(world.held.write("rob.urdf", document));
    const std::filesystem::path root = world.held.root() / "rob";
    meios::scanner_registry registry;
    meios::emit_result out{meios::emit_status::ok, 0, 0};
    const meios::asset_manifest manifest =
            meios::bundle_to_folder(first, world.sources, registry, meios::folder_request{root, "rob", meios::collision_options{false}, false}, out, world.log);

    REQUIRE(out.status == meios::emit_status::ok);
    REQUIRE(manifest.entries.size() == 1);
    CHECK(manifest.entries.front().dest_relative == "meshes/pkg/meshes/base.stl");
    CHECK(manifest.unresolved.empty());
    CHECK(include_tree::read_file(root / "rob.urdf").find("<uri>package://pkg/meshes/m.dae</uri>") != std::string::npos);
    CHECK(by_anchor(world.load(root / "rob.urdf").extensions) == delivered);
}

TEST_CASE("a carriage return in extension text survives a write and a second load", "[bundle][extension]")
{
    packages world;
    const meios::model<double> first =
            world.load(world.held.write("cr.urdf", R"(<robot name="cr"><gazebo><note v="x&#13;y">a&#13;b&#13;&#10;c</note></gazebo><link name="base_link"/></robot>)"));
    REQUIRE(first.extensions.size() == 1);
    REQUIRE(first.extensions.front().children.size() == 1);
    REQUIRE(first.extensions.front().children.front().text == "a\rb\r\nc");
    REQUIRE(first.extensions.front().children.front().attributes.front().value == "x\ry");

    std::ostringstream flat;
    REQUIRE(meios::flatten(first, flat, world.log).status == meios::emit_status::ok);
    CHECK(flat.str().find('\r') == std::string::npos);
    CHECK(by_anchor(world.load(world.held.write("flat.urdf", flat.str())).extensions) == by_anchor(first.extensions));

    const std::filesystem::path root = world.held.root() / "cr";
    meios::scanner_registry registry;
    meios::emit_result out{meios::emit_status::ok, 0, 0};
    meios::bundle_to_folder(first, world.sources, registry, meios::folder_request{root, "cr", meios::collision_options{false}, false}, out, world.log);
    REQUIRE(out.status == meios::emit_status::ok);
    CHECK(by_anchor(world.load(root / "cr.urdf").extensions) == by_anchor(first.extensions));
}
