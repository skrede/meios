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
#include <vector>
#include <filesystem>

using asset_places_fixture::only;
using asset_places_fixture::attempt;
using asset_origin_fixture::mesh;
using asset_origin_fixture::mesh_of;
using asset_origin_fixture::link_of;
using asset_origin_fixture::joined_to;
using include_tree::robot;
using include_tree::include;
using served_document_fixture::layered;
using served_document_fixture::written;
using served_document_fixture::mesh_bytes;

namespace
{

const meios::served_reference top{"p", "top.xacro"};
const std::string mesh_beside = link_of("a", mesh("$(dirname)/a.stl"));

bool refuses_the_command(const attempt &made)
{
    return !made.loaded && only(made, meios::level::error, meios::diagnostic_code::unknown_substitution)
            && made.records.front().message.find("served as bytes") != std::string::npos && made.records.front().message.find("package://") != std::string::npos;
}

}

TEST_CASE("the directory command refuses in a document served as bytes, in a mesh, in extension text and in an expression", "[urdf][load][source][served][dirname]")
{
    const std::string plugin = "<gazebo><plugin name=\"c\"><file>$(dirname)/c.yaml</file></plugin></gazebo>";
    const std::string read   = "<xacro:property name=\"here\" value=\"$(dirname)\"/><link name=\"${here}\"/>";
    for(const std::string &body : {mesh_beside, "<link name=\"b\"/>" + plugin, read})
    {
        INFO(body);
        layered layers;
        layers.memory({{"p", "top.xacro", robot(body)}, {"p", "a.stl", "layer"}});
        REQUIRE(layers.sources().locate("p", "a.stl", layers.log()).has_value());
        CHECK(refuses_the_command(layers.load(top)));
    }
}

TEST_CASE("the directory command refuses in an included file served as bytes and names the directory of the file on disk around it", "[urdf][load][source][served][dirname]")
{
    const include_tree::tree held;
    held.write("a.stl", "disk");
    layered layers;
    layers.memory({{"p", "asks.xacro", robot(mesh_beside)}, {"p", "plain.xacro", robot("<link name=\"b\"/>")}});

    CHECK(refuses_the_command(layers.load(held.write("over.xacro", robot(include("package://p/asks.xacro"))))));

    const std::filesystem::path around = held.write("around.xacro", robot(include("package://p/plain.xacro") + mesh_beside + joined_to("a", "b")));
    const attempt made = layers.load(around);
    CHECK(mesh_of(held, made.loaded, "a") == "a.stl");
    CHECK(made.records.empty());
}

TEST_CASE("a property holding the directory command is judged by the document that writes it", "[urdf][load][source][served][dirname]")
{
    const std::string property = "<xacro:property name=\"here\" value=\"$(dirname)\"/>";
    const std::string reading  = link_of("a", mesh("${here}/a.stl"));
    const include_tree::tree held;
    held.write("a.stl", "disk");
    layered layers;
    layers.memory({{"p", "sets.xacro", robot(property)}, {"p", "reads.xacro", robot(reading)}});

    CHECK(refuses_the_command(layers.load(held.write("reader.xacro", robot(include("package://p/sets.xacro") + reading)))));
    CHECK(mesh_bytes(layers.load(held.write("setter.xacro", robot(property + include("package://p/reads.xacro")))), "a") == "disk");
}

TEST_CASE("the directory command names the package's directory in a document a directory layer serves", "[urdf][load][source][served][dirname]")
{
    const include_tree::tree held;
    layered layers;
    layers.directory(written(held, "ws", {{"p", "top.xacro", robot(mesh_beside)}, {"p", "a.stl", "layer"}}));

    const attempt made = layers.load(top);
    CHECK(mesh_bytes(made, "a") == "layer");
    CHECK(made.records.empty());
}
