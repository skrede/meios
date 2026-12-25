#include "xacro_include_tree.h"
#include "load_asset_origin_fixture.h"
#include "load_asset_places_fixture.h"
#include "load_served_document_fixture.h"

#include <meios/urdf.h>

#include <meios/io/served_reference.h>

#include <meios/diagnostic/level.h>
#include <meios/diagnostic/diagnostic_code.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <filesystem>

using asset_places_fixture::only;
using asset_places_fixture::attempt;
using asset_origin_fixture::mesh;
using asset_origin_fixture::link_of;
using include_tree::robot;
using include_tree::include;
using served_document_fixture::layered;
using served_document_fixture::written;
using served_document_fixture::mesh_bytes;

namespace
{

const meios::served_reference top{"p", "top.xacro"};
const std::string mesh_joined = link_of("a", mesh("${xacro.abs_filename('a.stl')}"));

bool refuses_the_join(const attempt &made)
{
    return !made.loaded && only(made, meios::level::error, meios::diagnostic_code::expression_error)
            && made.records.front().message.find("served as bytes") != std::string::npos && made.records.front().message.find("package://") != std::string::npos;
}

}

TEST_CASE("abs_filename refuses a relative name in a document served as bytes, in a mesh, in extension text and in a name", "[urdf][load][source][served][abs_filename]")
{
    const std::string plugin = "<link name=\"b\"/><gazebo><plugin name=\"c\"><file>${abs_filename('a.stl')}</file></plugin></gazebo>";
    const std::string read   = "<xacro:property name=\"here\" value=\"${xacro.abs_filename('a.stl')}\"/><link name=\"${here}\"/>";
    for(const std::string &body : {mesh_joined, plugin, read})
    {
        INFO(body);
        layered layers;
        layers.memory({{"p", "top.xacro", robot(body)}, {"p", "a.stl", "layer"}});
        REQUIRE(layers.sources().locate("p", "a.stl", layers.log()).has_value());
        CHECK(refuses_the_join(layers.load(top)));
    }
}

TEST_CASE("an include through abs_filename does not enter a file beside the copy of a document served as bytes", "[urdf][load][source][served][abs_filename]")
{
    const std::string plugin = "<link name=\"b\"/><gazebo><file>$(dirname)/c.yaml</file></gazebo>";
    layered layers;
    layers.memory({{"p", "top.xacro", robot(include("${xacro.abs_filename('part.xacro')}"))}, {"p", "part.xacro", robot(plugin)}});
    REQUIRE(layers.sources().locate("p", "part.xacro", layers.log()).has_value());

    CHECK(refuses_the_join(layers.load(top)));
}

TEST_CASE("abs_filename refuses in an included file served as bytes and joins in the file on disk around it", "[urdf][load][source][served][abs_filename]")
{
    const include_tree::tree held;
    held.write("a.stl", "disk");
    layered layers;
    layers.memory({{"p", "asks.xacro", robot(mesh_joined)}, {"p", "plain.xacro", robot("<xacro:property name=\"unread\" value=\"1\"/>")}});

    CHECK(refuses_the_join(layers.load(held.write("over.xacro", robot(include("package://p/asks.xacro"))))));

    const attempt made = layers.load(held.write("around.xacro", robot(include("package://p/plain.xacro") + mesh_joined)));
    CHECK(mesh_bytes(made, "a") == "disk");
    CHECK(made.records.empty());
}

TEST_CASE("abs_filename is judged by the document that reads a property or calls a macro", "[urdf][load][source][served][abs_filename]")
{
    const std::string property = "<xacro:property name=\"here\" value=\"${xacro.abs_filename('a.stl')}\"/>";
    const std::string macro    = "<xacro:macro name=\"shown\">" + mesh_joined + "</xacro:macro>";
    const std::string reading  = link_of("a", mesh("${here}"));
    const include_tree::tree held;
    held.write("a.stl", "disk");
    layered layers;
    layers.memory({{"p", "sets.xacro", robot(property)}, {"p", "reads.xacro", robot(reading)}, {"p", "defines.xacro", robot(macro)}, {"p", "calls.xacro", robot("<xacro:shown/>")}});

    CHECK(mesh_bytes(layers.load(held.write("reader.xacro", robot(include("package://p/sets.xacro") + reading))), "a") == "disk");
    CHECK(mesh_bytes(layers.load(held.write("caller.xacro", robot(include("package://p/defines.xacro") + "<xacro:shown/>"))), "a") == "disk");
    CHECK(refuses_the_join(layers.load(held.write("setter.xacro", robot(property + include("package://p/reads.xacro"))))));
    CHECK(refuses_the_join(layers.load(held.write("definer.xacro", robot(macro + include("package://p/calls.xacro"))))));
}

TEST_CASE("abs_filename keeps an absolute name in a document served as bytes and joins in one a directory layer serves", "[urdf][load][source][served][abs_filename]")
{
    const include_tree::tree held;
    const std::string absolute = (held.root() / "c.yaml").generic_string();
    layered bytes;
    bytes.memory({{"p", "top.xacro", robot("<link name=\"${xacro.abs_filename('" + absolute + "')}\"/>")}});
    const attempt kept = bytes.load(top);
    REQUIRE(kept.loaded);
    CHECK(kept.loaded->robot.links.front().name == absolute);

    layered layers;
    layers.directory(written(held, "ws", {{"p", "top.xacro", robot(mesh_joined)}, {"p", "a.stl", "layer"}}));
    const attempt made = layers.load(top);
    CHECK(mesh_bytes(made, "a") == "layer");
    CHECK(made.records.empty());
}
