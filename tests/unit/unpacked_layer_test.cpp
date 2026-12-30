#include "xacro_include_tree.h"
#include "unpacked_layer_fixture.h"
#include "load_asset_places_fixture.h"
#include "load_served_document_fixture.h"

#include <meios/urdf.h>

#include <meios/io/served_reference.h>

#include <meios/diagnostic/missing_asset.h>
#include <meios/diagnostic/diagnostic_code.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <algorithm>
#include <filesystem>
#include <string_view>

using unpacked_layer_fixture::entry;
using unpacked_layer_fixture::layer;
using unpacked_layer_fixture::shelf;
using asset_places_fixture::attempt;
using served_document_fixture::layered;
using served_document_fixture::writing;
using served_document_fixture::mesh_bytes;

namespace
{

const std::vector<entry> meshes{{"p/meshes/link.stl", "listed", shelf::listed}, {"p/meshes/hidden.stl", "hidden", shelf::hidden}, {"p/meshes/torn.stl", "torn", shelf::listed}};

meios::urdf_load_options strict()
{
    meios::urdf_load_options opts;
    opts.on_missing = meios::missing_asset::fail;
    return opts;
}

std::vector<entry> with(std::vector<entry> entries, const std::string &rest, const std::string &bytes)
{
    entries.push_back({rest, bytes, shelf::listed});
    return entries;
}

attempt load_by_path(const include_tree::tree &held, const std::string &uri, const std::vector<std::string> &torn = {})
{
    layered stack;
    stack.source(layer(held, meshes, torn));
    return stack.load(held.write("doc/robot.xacro", writing(uri)), strict());
}

attempt load_beside(const include_tree::tree &held, const std::string &uri, const std::vector<std::string> &torn = {})
{
    layered stack;
    stack.source(layer(held, with(meshes, "p/urdf/robot.xacro", writing(uri)), torn));
    return stack.load(meios::served_reference{"p", "urdf/robot.xacro"}, strict());
}

// The top-level document's directory holds a file of the same name.
attempt load_included(const include_tree::tree &held, const std::string &uri, const std::vector<std::string> &torn = {}, const meios::urdf_load_options &opts = strict())
{
    held.write("doc/" + uri, "beside the top");
    layered stack;
    stack.source(layer(held, with(meshes, "p/part.xacro", writing(uri)), torn));
    return stack.load(held.write("doc/robot.xacro", include_tree::robot(include_tree::include("$(find p)/part.xacro"))), opts);
}

std::vector<attempt> every_road(const include_tree::tree &held, const std::string &name, const std::vector<std::string> &torn = {})
{
    std::vector<attempt> made;
    made.push_back(load_by_path(held, "$(find p)/meshes/" + name, torn));
    made.push_back(load_by_path(held, "file://" + (unpacked_layer_fixture::unpacked_root(held) / "p" / "meshes" / name).generic_string(), torn));
    made.push_back(load_beside(held, "../meshes/" + name, torn));
    return made;
}

bool tells_of_the_tear(const attempt &made)
{
    return std::ranges::any_of(made.records, [](const asset_places_fixture::noted &record) { return record.message.find("the crate is torn") != std::string::npos; });
}

}

TEST_CASE("a mesh below an unpacked package exists where the index holds it", "[urdf][load][mesh][source]")
{
    const include_tree::tree held;
    for(const attempt &made : every_road(held, "link.stl"))
        CHECK(mesh_bytes(made, "a") == "listed");
    CHECK(mesh_bytes(load_included(held, "meshes/link.stl"), "a") == "listed");
}

TEST_CASE("a mesh only the disk below an unpacked package holds is missing on every road", "[urdf][load][mesh][source]")
{
    const include_tree::tree held;
    for(const attempt &made : every_road(held, "hidden.stl"))
    {
        REQUIRE_FALSE(made.loaded.has_value());
        CHECK(made.loaded.error().code == meios::diagnostic_code::unresolved_asset);
    }
    CHECK(mesh_bytes(load_included(held, "meshes/hidden.stl"), "a") == "beside the top");
}

TEST_CASE("a mesh in a package nothing looked up by name is found through another", "[urdf][load][mesh][source]")
{
    const include_tree::tree held;
    const std::vector<entry> pair{{"a/top.xacro", writing("../b/meshes/x.stl"), shelf::listed}, {"b/meshes/x.stl", "b", shelf::listed}};
    layered found;
    found.source(layer(held, pair));
    CHECK(mesh_bytes(found.load(held.write("doc/robot.xacro", writing("$(find a)/../b/meshes/x.stl")), strict()), "a") == "b");

    const include_tree::tree other;
    layered beside;
    beside.source(layer(other, pair));
    CHECK(mesh_bytes(beside.load(meios::served_reference{"a", "top.xacro"}, strict()), "a") == "b");
}

TEST_CASE("a mesh its layer could not unpack refuses the load in the layer's words", "[urdf][load][mesh][source]")
{
    const include_tree::tree held;
    for(const attempt &made : every_road(held, "torn.stl", {"p/meshes/torn.stl"}))
    {
        CHECK_FALSE(made.loaded.has_value());
        CHECK(tells_of_the_tear(made));
    }
}

TEST_CASE("no copy beside the top-level document stands in for a mesh its layer could not unpack", "[urdf][load][mesh][source]")
{
    for(const meios::missing_asset policy : {meios::missing_asset::fail, meios::missing_asset::warn, meios::missing_asset::skip})
    {
        const include_tree::tree held;
        meios::urdf_load_options opts;
        opts.on_missing    = policy;
        const attempt made = load_included(held, "meshes/torn.stl", {"p/meshes/torn.stl"}, opts);
        CHECK_FALSE(made.loaded.has_value());
        CHECK(tells_of_the_tear(made));
    }
}

TEST_CASE("a path climbing out of an unpacked tree is refused by containment", "[urdf][load][mesh][containment][source]")
{
    const include_tree::tree held;
    held.write("outside.stl", "outside");
    const attempt made = load_by_path(held, "$(find p)/../../outside.stl");
    REQUIRE_FALSE(made.loaded.has_value());
    CHECK(made.loaded.error().code == meios::diagnostic_code::uncontained_asset);
}

TEST_CASE("a link leading into an unpacked tree is judged by the index too", "[urdf][load][mesh][source]")
{
    const include_tree::tree held;
    std::filesystem::create_directories(unpacked_layer_fixture::unpacked_root(held));
    if(!include_tree::linked(unpacked_layer_fixture::unpacked_root(held), held.root() / "link"))
        SKIP("this host makes no link");
    const std::string through = "file://" + (held.root() / "link" / "p" / "meshes").generic_string() + '/';
    CHECK(mesh_bytes(load_by_path(held, through + "link.stl"), "a") == "listed");
    CHECK_FALSE(load_by_path(held, through + "hidden.stl").loaded.has_value());
}

TEST_CASE("a file only the disk holds beside its document does not keep a relative package root from being tried", "[urdf][load][mesh][source]")
{
    const include_tree::tree held;
    held.write("meshes/hidden.stl", "elsewhere");
    std::filesystem::create_directories(held.root() / "here");
    const include_tree::working_directory here(held.root() / "here");
    layered stack;
    stack.source(layer(held, with(meshes, "p/urdf/robot.xacro", writing("../meshes/hidden.stl"))));
    meios::urdf_load_options opts;
    opts.package_roots = {"../meshes"};
    CHECK(mesh_bytes(stack.load(meios::served_reference{"p", "urdf/robot.xacro"}, opts), "a") == "elsewhere");
}

TEST_CASE("a second copy of a mesh is warned of where nothing unpacked its package yet", "[urdf][load][mesh][source]")
{
    const include_tree::tree held;
    layered stack;
    stack.source(layer(held,
                       {{"p/urdf/robot.xacro", include_tree::robot(include_tree::include("$(find t)/urdf/deep/part.xacro")), shelf::listed},
                        {"t/urdf/deep/part.xacro", writing("../../q/link.stl"), shelf::listed},
                        {"t/q/link.stl", "beside the part", shelf::listed},
                        {"q/link.stl", "beside the top", shelf::listed}}));
    const attempt made = stack.load(meios::served_reference{"p", "urdf/robot.xacro"}, strict());
    CHECK(mesh_bytes(made, "a") == "beside the part");
    CHECK(asset_places_fixture::warns_of_place(made));
}
