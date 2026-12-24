#include "xacro_include_tree.h"
#include "load_asset_origin_fixture.h"

#include <meios/urdf.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <string_view>

using include_tree::robot;
using include_tree::include;
using asset_origin_fixture::mesh;
using asset_origin_fixture::link_of;
using asset_origin_fixture::mesh_of;
using asset_origin_fixture::load_top;
using asset_origin_fixture::joined_to;
using asset_origin_fixture::visual_of;
using asset_origin_fixture::load_outcome;

namespace
{

const std::string own = mesh("meshes/m.stl");

const std::string in_lib   = "lib/meshes/m.stl";
const std::string in_parts = "parts/meshes/m.stl";
const std::string in_tools = "tools/meshes/m.stl";

const std::string sets_filename = "<xacro:attribute name=\"filename\" value=\"meshes/m.stl\"/>";

std::string macro(std::string_view name, std::string_view params, std::string_view body)
{
    return "<xacro:macro name=\"" + std::string(name) + "\" params=\"" + std::string(params) + "\">" + std::string(body) + "</xacro:macro>";
}

std::string insert(std::string_view block)
{
    return "<xacro:insert_block name=\"" + std::string(block) + "\"/>";
}

// The macros of lib/ and tools/ are read before parts/, and each directory, the top-level one too, has its own mesh.
struct source_tree
{
    source_tree()
    {
        for(const std::string at : {"", "lib/", "parts/", "tools/"})
            held.write(at + "meshes/m.stl", at);
        held.write("lib/macros.xacro",
                   robot(macro("body", "name", link_of("${name}", own)) + macro("holder", "name *shape", link_of("${name}", insert("shape")))
                         + macro("pair", "*shape", link_of("a", insert("shape")) + link_of("b", insert("shape")) + joined_to("a", "b"))
                         + macro("boxed", "name *seen", "<link name=\"${name}\">" + insert("seen") + "</link>")
                         + macro("filled", "name **content", link_of("${name}", "<mesh>" + insert("content") + "</mesh>"))));
        held.write("tools/tools.xacro",
                   robot(macro("tool_mesh", "", own) + macro("set_filename", "", sets_filename)
                         + macro("passes_on", "name *shape", "<xacro:holder name=\"${name}\">" + insert("shape") + "</xacro:holder>")));
    }

    load_outcome load(std::string_view part, std::string_view top = "") const
    {
        held.write("parts/part.xacro", robot(part));
        return load_top(held, include("lib/macros.xacro") + include("tools/tools.xacro") + include("parts/part.xacro") + std::string(top));
    }

    std::string mesh_from(std::string_view part, std::string_view link = "a") const
    {
        return mesh_of(held, load(part), link);
    }

    include_tree::tree held;
};

}

TEST_CASE("a mesh of a macro body resolves beside the file defining the macro, wherever it is called", "[urdf][load][mesh][xacro]")
{
    const source_tree sources;

    CHECK(mesh_of(sources.held, sources.load("", "<xacro:body name=\"a\"/>"), "a") == in_lib);
    CHECK(sources.mesh_from("<xacro:body name=\"a\"/>") == in_lib);
    CHECK(sources.mesh_from("<xacro:call macro=\"body\" name=\"a\"/>") == in_lib);
}

TEST_CASE("a mesh of a block argument resolves beside the file the block is written in", "[urdf][load][mesh][xacro]")
{
    const source_tree sources;

    CHECK(sources.mesh_from("<xacro:holder name=\"a\">" + own + "</xacro:holder>") == in_parts);
    CHECK(sources.mesh_from("<xacro:boxed name=\"a\">" + visual_of(own) + "</xacro:boxed>") == in_parts);
    CHECK(sources.mesh_from("<xacro:passes_on name=\"a\">" + own + "</xacro:passes_on>") == in_parts);

    const load_outcome twice = sources.load("<xacro:pair>" + own + "</xacro:pair>");
    CHECK(mesh_of(sources.held, twice, "a") == in_parts);
    CHECK(mesh_of(sources.held, twice, "b") == in_parts);
}

TEST_CASE("a macro called inside a block argument keeps the file defining it", "[urdf][load][mesh][xacro]")
{
    const source_tree sources;
    const std::string called = "<xacro:tool_mesh/>";

    CHECK(sources.mesh_from("<xacro:holder name=\"a\">" + called + "</xacro:holder>") == in_tools);
    CHECK(sources.mesh_from("<xacro:boxed name=\"a\">" + visual_of(called) + "</xacro:boxed>") == in_tools);
    CHECK(sources.mesh_from("<xacro:passes_on name=\"a\">" + called + "</xacro:passes_on>") == in_tools);

    const load_outcome twice = sources.load("<xacro:pair>" + called + "</xacro:pair>");
    CHECK(mesh_of(sources.held, twice, "a") == in_tools);
    CHECK(mesh_of(sources.held, twice, "b") == in_tools);
}

TEST_CASE("a file included inside a block argument keeps its own place", "[urdf][load][mesh][xacro]")
{
    const source_tree sources;
    sources.held.write("parts/deep/meshes/m.stl", "deep");
    sources.held.write("parts/deep/mesh.xacro", robot(own));

    CHECK(sources.mesh_from("<xacro:holder name=\"a\">" + include("deep/mesh.xacro") + "</xacro:holder>") == "parts/deep/meshes/m.stl");
}

TEST_CASE("a mesh of a block property resolves beside the file defining the property", "[urdf][load][mesh][xacro]")
{
    const source_tree sources;
    const std::string defined = "<xacro:property name=\"shape\">" + own + "</xacro:property>";

    CHECK(mesh_of(sources.held, sources.load(defined, link_of("a", insert("shape"))), "a") == in_parts);
    CHECK(mesh_of(sources.held, sources.load(defined, "<xacro:holder name=\"a\">" + insert("shape") + "</xacro:holder>"), "a") == in_parts);
}

TEST_CASE("a filename set by xacro:attribute takes the file the xacro:attribute stands in", "[urdf][load][mesh][xacro]")
{
    const source_tree sources;
    const std::string called = "<xacro:set_filename/>";

    CHECK(sources.mesh_from(link_of("a", "<mesh>" + sets_filename + "</mesh>")) == in_parts);
    CHECK(sources.mesh_from(link_of("a", "<mesh>" + called + "</mesh>")) == in_tools);
    CHECK(sources.mesh_from(link_of("a", "<mesh filename=\"meshes/none.stl\">" + called + "</mesh>")) == in_tools);
    CHECK(sources.mesh_from("<xacro:holder name=\"a\"><mesh>" + called + "</mesh></xacro:holder>") == in_tools);
    CHECK(sources.mesh_from("<xacro:holder name=\"a\"><mesh>" + sets_filename + "</mesh></xacro:holder>") == in_parts);
}

TEST_CASE("a filename carried from an argument to the element its content lands in keeps its file", "[urdf][load][mesh][xacro]")
{
    const source_tree sources;

    CHECK(sources.mesh_from("<xacro:filled name=\"a\"><args>" + sets_filename + "</args></xacro:filled>") == in_parts);
    CHECK(sources.mesh_from("<xacro:filled name=\"a\"><args><xacro:set_filename/></args></xacro:filled>") == in_tools);
}

TEST_CASE("a renamed element and one under a condition resolve beside the file they are written in", "[urdf][load][mesh][xacro]")
{
    const source_tree sources;

    CHECK(sources.mesh_from(link_of("a", "<xacro:element xacro:name=\"mesh\" filename=\"meshes/m.stl\"/>")) == in_parts);
    CHECK(sources.mesh_from(link_of("a", "<xacro:if value=\"true\">" + own + "</xacro:if>")) == in_parts);
    CHECK(sources.mesh_from(link_of("a", "<xacro:unless value=\"${1 == 2}\">" + own + "</xacro:unless>")) == in_parts);
}

TEST_CASE("a value defined in another file does not change the file of the attribute reading it", "[urdf][load][mesh][xacro]")
{
    const source_tree sources;
    const std::string part = link_of("a", mesh("${dir}/m.stl"));

    for(const std::string lazy : {"true", "false"})
    {
        INFO("lazy_eval " << lazy);
        sources.held.write("tools/dir.xacro", robot("<xacro:property name=\"stem\" value=\"meshes\"/><xacro:property name=\"dir\" value=\"${stem}\" lazy_eval=\"" + lazy + "\"/>"));
        CHECK(sources.mesh_from(include("../tools/dir.xacro") + part) == in_parts);
    }
    CHECK(sources.mesh_from("<xacro:macro name=\"dir\" params=\"name file\">" + link_of("${name}", mesh("${file}")) + "</xacro:macro><xacro:dir name=\"a\" file=\"meshes/m.stl\"/>") == in_parts);
}
