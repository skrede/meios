#include "xacro_include_tree.h"
#include "load_asset_origin_fixture.h"
#include "load_asset_places_fixture.h"
#include "load_served_document_fixture.h"

#include <meios/urdf.h>

#include <meios/io/package_source.h>
#include <meios/io/resolved_asset.h>
#include <meios/io/served_reference.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <optional>
#include <filesystem>
#include <string_view>

using asset_places_fixture::attempt;
using asset_origin_fixture::mesh;
using asset_origin_fixture::mesh_of;
using asset_origin_fixture::link_of;
using asset_origin_fixture::joined_to;
using served_document_fixture::entry;
using served_document_fixture::layered;
using served_document_fixture::writing;
using served_document_fixture::written;
using served_document_fixture::mesh_bytes;

namespace
{

const meios::served_reference plain{"p", "urdf/top.urdf"};
const meios::served_reference expanded{"p", "urdf/top.xacro"};

std::vector<entry> one_mesh()
{
    return {{"p", "urdf/top.urdf", writing("../meshes/a.stl")}, {"p", "meshes/a.stl", "serving"}};
}

std::vector<entry> with_part()
{
    const std::string part = include_tree::robot(joined_to("a", "b") + link_of("b", mesh("../meshes/b.stl")));
    const std::string top  = include_tree::robot(link_of("a", mesh("../meshes/a.stl")) + include_tree::include("parts/part.xacro"));
    return {{"p", "urdf/top.xacro", top}, {"p", "meshes/a.stl", "outer"}, {"p", "urdf/parts/part.xacro", part}, {"p", "urdf/meshes/b.stl", "inner"}};
}

// One layer over two directories, so a sibling it holds need not lie beside the document on disk.
struct overlaid
{
    std::vector<std::filesystem::path> roots;

    static meios::capability_descriptor capabilities()
    {
        return {meios::source_kind::directory, false};
    }

    std::optional<std::filesystem::path> path_of(std::string_view package, std::string_view relative) const
    {
        for(const std::filesystem::path &root : roots)
            if(std::filesystem::exists(root / package / relative))
                return root / package / relative;
        return std::nullopt;
    }

    std::optional<meios::resolved_asset> locate(std::string_view package, std::string_view relative)
    {
        const std::optional<std::filesystem::path> found = path_of(package, relative);
        return found ? std::optional{meios::resolved_asset{*found}} : std::nullopt;
    }
};

}

TEST_CASE("a document in a memory layer loads by package and path with the mesh of that layer", "[urdf][load][source][served]")
{
    layered memory;
    memory.memory(one_mesh());

    // The second load finds the copies of the first beside the document's own.
    for(int round = 0; round < 2; ++round)
    {
        const attempt made = memory.load(plain);
        CHECK(mesh_bytes(made, "a") == "serving");
        CHECK(made.records.empty());
    }
}

TEST_CASE("the same document in a directory layer names the mesh on disk", "[urdf][load][source][served]")
{
    const include_tree::tree held;
    layered directory;
    directory.directory(written(held, "R", one_mesh()));
    const attempt made = directory.load(plain);

    CHECK(mesh_of(held, made.loaded, "a") == "R/p/meshes/a.stl");
    CHECK(made.records.empty());
}

TEST_CASE("an include of a served document and the mesh it writes come from the serving layer", "[urdf][load][source][served][include]")
{
    const include_tree::tree held;
    layered memory;
    layered directory;
    memory.memory(with_part());
    directory.directory(written(held, "R", with_part()));

    for(layered *layer : {&memory, &directory})
    {
        const attempt made = layer->load(expanded);
        CHECK(mesh_bytes(made, "a") == "outer");
        CHECK(mesh_bytes(made, "b") == "inner");
        CHECK(made.records.empty());
    }
}

TEST_CASE("a served document's mesh comes from the layer that served it, not from one above or below", "[urdf][load][source][served]")
{
    const include_tree::tree held;
    const std::vector<entry> decoy{{"p", "meshes/a.stl", "decoy"}};
    layered memory;
    layered directory;
    memory.memory(decoy).memory(one_mesh()).memory(decoy);
    directory.memory(decoy).directory(written(held, "R", one_mesh())).memory(decoy);

    CHECK(mesh_bytes(memory.load(plain), "a") == "serving");
    CHECK(mesh_bytes(directory.load(plain), "a") == "serving");
}

TEST_CASE("a layer naming paths is asked for a mesh nothing lies beside the served file", "[urdf][load][source][served]")
{
    const include_tree::tree held;
    held.write("one/p/urdf/top.urdf", writing("meshes/a.stl"));
    held.write("two/p/urdf/meshes/a.stl", "sibling");
    layered layers;
    layers.memory({{"p", "urdf/meshes/a.stl", "decoy"}}).source(overlaid{{held.root() / "one", held.root() / "two"}});
    CHECK(mesh_bytes(layers.load(plain), "a") == "sibling");

    const std::filesystem::path beside = held.write("one/p/urdf/robot.xacro", include_tree::robot(include_tree::include("package://p/urdf/top.urdf")));
    CHECK(mesh_bytes(layers.load(beside), "a") == "sibling");
    CHECK(mesh_bytes(layers.load(held.write("T/robot.xacro", include_tree::read_file(beside))), "a") == "sibling");
}
