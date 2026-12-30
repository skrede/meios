#include "xacro_include_tree.h"
#include "flatten_rebased_fixture.h"
#include "load_asset_origin_fixture.h"
#include "load_asset_places_fixture.h"

#include <meios/urdf.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <filesystem>
#include <string_view>

using asset_origin_fixture::mesh;
using asset_origin_fixture::link_of;
using asset_origin_fixture::joined_to;
using asset_places_fixture::part_writing;
using asset_places_fixture::top_over_part;
using asset_places_fixture::warns_of_place;
using flatten_rebased_fixture::texts;
using flatten_rebased_fixture::contents;
using flatten_rebased_fixture::reloads_as;
using flatten_rebased_fixture::round_trip;
using flatten_rebased_fixture::flatten_and_load;

namespace
{

std::string textured(std::string_view filename)
{
    return include_tree::robot("<material name=\"m\"><texture filename=\"" + std::string(filename) + "\"/></material><link name=\"a\"/>");
}

// Two files of one name in two directories, each named by the same text.
std::filesystem::path top_over_two_sides(const include_tree::tree &held)
{
    held.write("left/part.xacro", include_tree::robot(link_of("l", mesh("meshes/a.stl"))));
    held.write("right/part.xacro", include_tree::robot(link_of("r", mesh("meshes/a.stl"))));
    held.write("left/meshes/a.stl", "left");
    held.write("right/meshes/a.stl", "right");
    return held.write("top.xacro", include_tree::robot(include_tree::include("left/part.xacro") + include_tree::include("right/part.xacro") + joined_to("l", "r")));
}

meios::urdf_load_options under_ws(const include_tree::tree &held)
{
    meios::urdf_load_options opts;
    opts.package_roots = {held.root() / "ws"};
    return opts;
}

// A description of the package a that includes one file, which writes the one mesh.
std::filesystem::path top_in_a(const include_tree::tree &held, std::string_view included, const std::string &a = "ws/a")
{
    return held.write(a + "/urdf/top.xacro", include_tree::robot(include_tree::include(included)));
}

}

TEST_CASE("a mesh beside an included file is flattened to a path that loads the same file", "[urdf][flatten][mesh]")
{
    const include_tree::tree held;
    held.write("parts/meshes/a.stl", "part");

    reloads_as(flatten_and_load(top_over_part(held, "meshes/a.stl")), {"parts/meshes/a.stl"});
}

TEST_CASE("a mesh the top-level document writes is flattened byte for byte", "[urdf][flatten][mesh]")
{
    const include_tree::tree held;
    held.write("meshes/t.stl", "top");
    held.write("parts/meshes/a.stl", "part");
    held.write("parts/part.xacro", include_tree::robot(link_of("a", mesh("./meshes/a.stl"))));
    const std::string body = link_of("t", mesh("./meshes/t.stl")) + include_tree::include("parts/part.xacro") + joined_to("t", "a");

    reloads_as(flatten_and_load(held.write("top.xacro", include_tree::robot(body))), {"./meshes/t.stl", "parts/meshes/a.stl"});
}

TEST_CASE("a mesh of an included file found beside the top-level document alone keeps its text", "[urdf][flatten][mesh]")
{
    const include_tree::tree held;
    held.write("meshes/a.stl", "top");
    const round_trip trip = flatten_and_load(top_over_part(held, "./meshes/a.stl"));

    CHECK(warns_of_place(trip.first));
    reloads_as(trip, {"./meshes/a.stl"});
}

TEST_CASE("a texture beside an included file is flattened to a path that loads the same file", "[urdf][flatten][texture]")
{
    const include_tree::tree held;
    held.write("parts/t/a.png", "part");
    held.write("parts/part.xacro", textured("t/a.png"));

    reloads_as(flatten_and_load(held.write("top.xacro", include_tree::robot(include_tree::include("parts/part.xacro")))), {"parts/t/a.png"});
}

TEST_CASE("two included files writing one text for two files keep both files", "[urdf][flatten][mesh]")
{
    const include_tree::tree held;
    const round_trip trip = flatten_and_load(top_over_two_sides(held));

    reloads_as(trip, {"left/meshes/a.stl", "right/meshes/a.stl"});
    CHECK(contents(trip.again) == std::vector<std::string>{"left", "right"});
}

TEST_CASE("where both places hold a mesh the flattened path names the writing file's copy", "[urdf][flatten][mesh]")
{
    const include_tree::tree held;
    held.write("meshes/a.stl", "top");
    held.write("parts/meshes/a.stl", "part");
    const round_trip trip = flatten_and_load(top_over_part(held, "meshes/a.stl"));

    CHECK(warns_of_place(trip.first));
    reloads_as(trip, {"parts/meshes/a.stl"});
    CHECK(contents(trip.again) == std::vector<std::string>{"part"});
}

TEST_CASE("a mesh of a file included from another package is flattened to a package reference", "[urdf][flatten][mesh]")
{
    const include_tree::tree held;
    held.write("ws/b/urdf/part.xacro", part_writing("../meshes/m.stl"));
    held.write("ws/b/meshes/m.stl", "b");

    reloads_as(flatten_and_load(top_in_a(held, "package://b/urdf/part.xacro"), under_ws(held)), {"package://b/meshes/m.stl"});
}

TEST_CASE("a mesh of a file found in the top-level document's own package is flattened to a relative path", "[urdf][flatten][mesh]")
{
    const include_tree::tree held;
    held.write("ws/a/parts/part.xacro", part_writing("meshes/m.stl"));
    held.write("ws/a/parts/meshes/m.stl", "a");

    reloads_as(flatten_and_load(top_in_a(held, "$(find a)/parts/part.xacro"), under_ws(held)), {"../parts/meshes/m.stl"});
}

TEST_CASE("a flattened path from a linked directory does not lead to another file through the link", "[urdf][flatten][mesh][link]")
{
    const include_tree::tree held;
    held.write("ws/a/parts/part.xacro", part_writing("meshes/m.stl"));
    held.write("ws/a/parts/meshes/m.stl", "a");
    held.write("ws/a/ws/a/parts/meshes/m.stl", "decoy");
    const std::filesystem::path top = top_in_a(held, "$(find a)/parts/part.xacro");
    if(!include_tree::linked(top.parent_path(), held.root() / "link"))
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }

    // Windows folds a `..` before it follows a link, so the path that is right there is another one.
    const round_trip trip = flatten_and_load(held.root() / "link/top.xacro", under_ws(held));
    REQUIRE(contents(trip.first) == std::vector<std::string>{"a"});
    CHECK(texts(trip.first).front().starts_with("../"));
    reloads_as(trip, texts(trip.first));
}

TEST_CASE("a flattened path into a linked package directory loads the same file", "[urdf][flatten][mesh][link]")
{
    const include_tree::tree held;
    for(const std::string package : {"a", "b"})
    {
        held.write("store/" + package + "/package.xml", "<package format=\"3\"><name>" + package + "</name></package>");
        held.write("store/" + package + "/parts/part.xacro", part_writing("meshes/m.stl"));
        held.write("store/" + package + "/parts/meshes/m.stl", package);
    }
    std::filesystem::create_directories(held.root() / "ws");
    if(!include_tree::linked(held.root() / "store/a", held.root() / "ws/a") || !include_tree::linked(held.root() / "store/b", held.root() / "ws/b"))
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }

    reloads_as(flatten_and_load(top_in_a(held, "$(find a)/parts/part.xacro"), under_ws(held)), {"../parts/meshes/m.stl"});
    reloads_as(flatten_and_load(top_in_a(held, "$(find b)/parts/part.xacro"), under_ws(held)), {"package://b/parts/meshes/m.stl"});
    reloads_as(flatten_and_load(top_in_a(held, "$(find a)/parts/part.xacro", "store/a"), under_ws(held)), {"../../../ws/a/parts/meshes/m.stl"});
}

TEST_CASE("a percent sign, an ampersand and a letter outside ASCII pass through a flattened path unchanged", "[urdf][flatten][mesh][encoding]")
{
    const include_tree::tree held;
    held.write("my part%20/a & b.stl", "first");
    held.write("my part%20/d\xC3\xA9j\xC3\xA0.stl", "second");
    held.write("my part%20/one.xacro", include_tree::robot(link_of("one", mesh("a &amp; b.stl"))));
    held.write("my part%20/two.xacro", include_tree::robot(link_of("two", mesh("d\xC3\xA9j\xC3\xA0.stl"))));
    const std::string body = include_tree::include("my part%20/one.xacro") + include_tree::include("my part%20/two.xacro") + joined_to("one", "two");

    reloads_as(flatten_and_load(held.write("top.xacro", include_tree::robot(body))), {"my part%20/a & b.stl", "my part%20/d\xC3\xA9j\xC3\xA0.stl"});
}
