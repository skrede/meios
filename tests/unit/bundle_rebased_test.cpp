#include "xacro_include_tree.h"
#include "flatten_rebased_fixture.h"
#include "load_asset_origin_fixture.h"
#include "load_asset_places_fixture.h"
#include "load_served_document_fixture.h"

#include <meios/io.h>
#include <meios/urdf.h>
#include <meios/bundle.h>

#include <meios/diagnostic/log_sink.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <filesystem>
#include <string_view>

using asset_origin_fixture::mesh;
using asset_origin_fixture::link_of;
using asset_origin_fixture::joined_to;
using asset_places_fixture::attempt;
using asset_places_fixture::load_noted;
using asset_places_fixture::part_writing;
using served_document_fixture::layered;
using served_document_fixture::writing;
using flatten_rebased_fixture::texts;
using flatten_rebased_fixture::contents;
using flatten_rebased_fixture::names_a_temporary_directory;

namespace
{

// The bundle is loaded with its parent directory as the only package root, so no original file can answer for a copy.
void bundles_to_the_same_files(const include_tree::tree &held, const attempt &made, meios::source_stack &sources, const std::vector<std::string> &expected)
{
    REQUIRE(contents(made) == expected);
    const std::filesystem::path bundle = held.root() / "out/bun";
    meios::log_sink silent;
    meios::scanner_registry registry;
    meios::emit_result out{meios::emit_status::ok, 0, 0};
    meios::bundle_to_folder(made.loaded->robot, sources, registry, {bundle, "bun", meios::collision_options{false}, false}, out, silent);
    CHECK(out.status == meios::emit_status::ok);

    meios::urdf_load_options bundled;
    bundled.package_roots = {held.root() / "out"};
    const attempt again   = load_noted(bundle / "bun.urdf", bundled);
    CHECK(contents(again) == expected);
    CHECK(again.records.empty());
    CHECK_FALSE(names_a_temporary_directory(include_tree::read_file(bundle / "bun.urdf")));
}

void bundles_to_the_same_files(const include_tree::tree &held, const attempt &made, const std::vector<std::string> &expected)
{
    meios::source_stack sources;
    bundles_to_the_same_files(held, made, sources, expected);
}

meios::urdf_load_options under_ws(const include_tree::tree &held)
{
    meios::urdf_load_options opts;
    opts.package_roots = {held.root() / "ws"};
    return opts;
}

// The top-level document and the file it includes each write a mesh.
std::string top_with_own(std::string_view filename, std::string_view included)
{
    return include_tree::robot(link_of("t", mesh(filename)) + include_tree::include(included) + joined_to("t", "a"));
}

}

TEST_CASE("one text three files write for three meshes bundles to three copies", "[bundle][mesh]")
{
    const include_tree::tree held;
    for(const std::string side : {"left", "right"})
    {
        held.write(side + "/part.xacro", include_tree::robot(link_of(side, mesh("meshes/a.stl"))));
        held.write(side + "/meshes/a.stl", side);
    }
    held.write("meshes/a.stl", "top");
    const std::string body = link_of("t", mesh("meshes/a.stl")) + include_tree::include("left/part.xacro") + include_tree::include("right/part.xacro") + joined_to("t", "left") +
            joined_to("t", "right");

    bundles_to_the_same_files(held, load_noted(held.write("top.xacro", include_tree::robot(body))), {"top", "left", "right"});
}

TEST_CASE("meshes of files included from the same and from another package bundle to the same files", "[bundle][mesh]")
{
    const include_tree::tree held;
    held.write("ws/a/urdf/meshes/m.stl", "own");
    for(const std::string package : {"a", "b"})
    {
        held.write("ws/" + package + "/parts/part.xacro", part_writing("meshes/m.stl"));
        held.write("ws/" + package + "/parts/meshes/m.stl", package);
        const std::filesystem::path top = held.write("ws/a/urdf/top.xacro", top_with_own("meshes/m.stl", "$(find " + package + ")/parts/part.xacro"));
        std::filesystem::remove_all(held.root() / "out");

        bundles_to_the_same_files(held, load_noted(top, under_ws(held)), {"own", package});
    }
}

TEST_CASE("a mesh of a description opened through a linked directory bundles to the same file", "[bundle][mesh][link]")
{
    const include_tree::tree held;
    held.write("real/meshes/a.stl", "top");
    held.write("real/parts/meshes/a.stl", "part");
    held.write("real/parts/part.xacro", part_writing("meshes/a.stl"));
    held.write("real/top.xacro", top_with_own("meshes/a.stl", "parts/part.xacro"));
    if(!include_tree::linked(held.root() / "real", held.root() / "link"))
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }

    bundles_to_the_same_files(held, load_noted(held.root() / "link/top.xacro"), {"top", "part"});
}

TEST_CASE("a mesh of a file included through a link beside the document bundles to the same file", "[bundle][mesh][link]")
{
    const include_tree::tree held;
    held.write("T/meshes/a.stl", "top");
    held.write("T/vendor/x/meshes/a.stl", "part");
    held.write("T/vendor/x/part.xacro", part_writing("meshes/a.stl"));
    if(!include_tree::linked(held.root() / "T/vendor/x", held.root() / "T/parts"))
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }

    bundles_to_the_same_files(held, load_noted(held.write("T/top.xacro", top_with_own("meshes/a.stl", "parts/part.xacro"))), {"top", "part"});
}

TEST_CASE("a mesh and a texture of a file served as bytes bundle to the layer's bytes", "[bundle][mesh][texture][served]")
{
    const include_tree::tree held;
    held.write("T/meshes/a.stl", "top");
    const std::string part = include_tree::robot("<material name=\"m\"><texture filename=\"../t/a.png\"/></material>" + link_of("a", mesh("../meshes/a.stl")));
    layered layers;
    layers.memory({{"p", "urdf/part.xacro", part}, {"p", "meshes/a.stl", "layer"}, {"p", "t/a.png", "image"}});
    const attempt made = layers.load(held.write("T/top.xacro", top_with_own("meshes/a.stl", "package://p/urdf/part.xacro")));

    bundles_to_the_same_files(held, made, layers.sources(), {"top", "layer", "image"});
}

TEST_CASE("a description served as bytes bundles the meshes of its included files", "[bundle][mesh][served]")
{
    const include_tree::tree held;
    layered layers;
    layers.memory({{"p", "urdf/top.xacro", top_with_own("meshes/a.stl", "../parts/part.xacro")},
                   {"p", "urdf/meshes/a.stl", "top"},
                   {"p", "parts/part.xacro", writing("meshes/a.stl")},
                   {"p", "parts/meshes/a.stl", "part"}});

    bundles_to_the_same_files(held, layers.load(meios::served_reference{"p", "urdf/top.xacro"}), layers.sources(), {"top", "part"});
}
