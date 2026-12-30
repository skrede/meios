#include "xacro_include_tree.h"
#include "load_asset_origin_fixture.h"

#include <meios/urdf.h>

#include <catch2/catch_test_macros.hpp>

#include <string>

using include_tree::robot;
using include_tree::include;
using asset_origin_fixture::mesh;
using asset_origin_fixture::link_of;
using asset_origin_fixture::mesh_of;
using asset_origin_fixture::load_top;
using asset_origin_fixture::joined_to;
using asset_origin_fixture::load_outcome;

TEST_CASE("a relative mesh written in an included file resolves beside that file", "[urdf][load][mesh][xacro]")
{
    const include_tree::tree held;
    held.write("parts/meshes/a.stl", "part");
    held.write("parts/part.xacro", robot(link_of("a", mesh("meshes/a.stl"))));

    CHECK(mesh_of(held, load_top(held, include("parts/part.xacro")), "a") == "parts/meshes/a.stl");
}

TEST_CASE("a mesh of the top-level document and one of an included file each resolve beside their own file", "[urdf][load][mesh][xacro]")
{
    const include_tree::tree held;
    held.write("meshes/t.stl", "top");
    held.write("parts/meshes/a.stl", "part");
    held.write("parts/part.xacro", robot(link_of("a", mesh("meshes/a.stl"))));

    const load_outcome loaded = load_top(held, link_of("t", mesh("meshes/t.stl")) + include("parts/part.xacro") + joined_to("t", "a"));

    CHECK(mesh_of(held, loaded, "t") == "meshes/t.stl");
    CHECK(mesh_of(held, loaded, "a") == "parts/meshes/a.stl");
}

TEST_CASE("each mesh of a chain of includes resolves beside the file at its own level", "[urdf][load][mesh][xacro]")
{
    const include_tree::tree held;
    for(const std::string at : {"", "one/", "one/two/", "one/two/three/"})
        held.write(at + "meshes/m.stl", at);
    held.write("one/one.xacro", robot(link_of("one", mesh("meshes/m.stl")) + include("two/two.xacro") + joined_to("one", "two")));
    held.write("one/two/two.xacro", robot(include("three/three.xacro") + link_of("two", mesh("meshes/m.stl")) + joined_to("two", "three")));
    held.write("one/two/three/three.xacro", robot(link_of("three", mesh("meshes/m.stl"))));

    const load_outcome loaded = load_top(held, include("one/one.xacro") + link_of("top", mesh("meshes/m.stl")) + joined_to("top", "one"));

    CHECK(mesh_of(held, loaded, "top") == "meshes/m.stl");
    CHECK(mesh_of(held, loaded, "one") == "one/meshes/m.stl");
    CHECK(mesh_of(held, loaded, "two") == "one/two/meshes/m.stl");
    CHECK(mesh_of(held, loaded, "three") == "one/two/three/meshes/m.stl");
}

TEST_CASE("an included mesh that lies only beside the top-level document still resolves there", "[urdf][load][mesh][xacro]")
{
    const include_tree::tree held;
    held.write("meshes/a.stl", "top");
    held.write("parts/part.xacro", robot(link_of("a", mesh("meshes/a.stl"))));

    CHECK(mesh_of(held, load_top(held, include("parts/part.xacro")), "a") == "meshes/a.stl");
}

TEST_CASE("a directory of the mesh's name beside the included file is not taken for the mesh", "[urdf][load][mesh][xacro]")
{
    const include_tree::tree held;
    held.write("meshes/a.stl", "top");
    held.write("parts/meshes/a.stl/inside", "a directory");
    held.write("parts/part.xacro", robot(link_of("a", mesh("meshes/a.stl"))));

    CHECK(mesh_of(held, load_top(held, include("parts/part.xacro")), "a") == "meshes/a.stl");
}

TEST_CASE("a plain description and an expanded one without an asset reference load", "[urdf][load][mesh]")
{
    const include_tree::tree held;
    held.write("meshes/t.stl", "top");

    CHECK(mesh_of(held, meios::load_urdf(held.write("plain.urdf", "<robot name=\"r\">" + link_of("t", mesh("meshes/t.stl")) + "</robot>")), "t") == "meshes/t.stl");
    CHECK(load_top(held, "<link name=\"${'b'}\"/>").has_value());
}

TEST_CASE("a mesh in a linked include resolves beside the link, by the name the file was included by", "[urdf][load][mesh][xacro]")
{
    const include_tree::tree held;
    held.write("parts/meshes/a.stl", "part");
    if(!include_tree::linked(held.write("real/part.xacro", robot(link_of("a", mesh("meshes/a.stl")))), held.root() / "parts" / "part.xacro"))
        SUCCEED("the host does not permit creating a symbolic link");
    else
        CHECK(mesh_of(held, load_top(held, include("parts/part.xacro")), "a") == "parts/meshes/a.stl");
}

TEST_CASE("a mesh in a file a package source answered resolves beside that file", "[urdf][load][mesh][source]")
{
    const include_tree::tree held;
    held.write("pkgs/p/urdf/meshes/a.stl", "package");
    held.write("pkgs/p/urdf/part.xacro", robot(link_of("a", mesh("meshes/a.stl"))));
    meios::urdf_load_options opts;
    opts.package_roots = {held.root() / "pkgs"};

    CHECK(mesh_of(held, meios::load_urdf(held.write("top.xacro", robot(include("package://p/urdf/part.xacro"))), opts), "a") == "pkgs/p/urdf/meshes/a.stl");
}

TEST_CASE("an included file reaches no mesh outside the directories that admit it", "[urdf][load][mesh][containment]")
{
    const include_tree::tree held;
    held.write("secret.stl", "outside");
    held.write("doc/parts/part.xacro", robot(link_of("a", mesh("../../secret.stl"))));
    meios::urdf_load_options opts;
    opts.on_missing = meios::missing_asset::fail;

    CHECK_FALSE(meios::load_urdf(held.write("doc/top.xacro", robot(include("parts/part.xacro"))), opts).has_value());
}
