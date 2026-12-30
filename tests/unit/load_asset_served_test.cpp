#include "xacro_include_tree.h"
#include "load_asset_origin_fixture.h"
#include "load_asset_places_fixture.h"
#include "load_served_document_fixture.h"

#include <meios/urdf.h>

#include <meios/diagnostic/level.h>
#include <meios/diagnostic/completeness.h>
#include <meios/diagnostic/missing_asset.h>
#include <meios/diagnostic/diagnostic_code.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <filesystem>
#include <string_view>

using asset_places_fixture::only;
using asset_places_fixture::names;
using asset_places_fixture::attempt;
using asset_places_fixture::warns_of_place;
using asset_origin_fixture::mesh_of;
using served_document_fixture::entry;
using served_document_fixture::layered;
using served_document_fixture::writing;
using served_document_fixture::bytes_at;
using served_document_fixture::mesh_bytes;

namespace
{

std::filesystem::path top_on_disk(const include_tree::tree &held)
{
    return held.write("T/top.xacro", include_tree::robot(include_tree::include("package://p/urdf/part.xacro")));
}

entry part(std::string_view filename = "meshes/a.stl")
{
    return {"p", "urdf/part.xacro", writing(filename)};
}

entry textured(std::string_view filename)
{
    return {"p", "urdf/part.xacro", include_tree::robot("<material name=\"m\"><texture filename=\"" + std::string(filename) + "\"/></material><link name=\"a\"/>")};
}

std::string texture_bytes(const attempt &made)
{
    return made.loaded ? bytes_at(made.loaded->robot.materials.front().resolved_texture) : "refused";
}

bool says(const attempt &made, std::string_view text)
{
    return made.records.front().message.find(text) != std::string::npos;
}

}

TEST_CASE("a mesh of an included file served as bytes comes from its layer whatever was read before", "[urdf][load][mesh][source][served]")
{
    const include_tree::tree held;
    const std::filesystem::path top = top_on_disk(held);
    layered layers;
    layers.memory({part("../meshes/a.stl"), {"p", "meshes/a.stl", "layer"}, {"p", "other.urdf", writing("meshes/a.stl")}, {"p", "urdf/meshes/a.stl", "elsewhere"}});

    for(int round = 0; round < 2; ++round)
    {
        const attempt made = layers.load(top);
        CHECK(mesh_bytes(made, "a") == "layer");
        CHECK(made.records.empty());
        CHECK(mesh_bytes(layers.load(meios::served_reference{"p", "other.urdf"}), "a") == "layer");
    }
}

TEST_CASE("a mesh the serving layer lacks is taken from beside the top-level document with one warning", "[urdf][load][mesh][source][served]")
{
    const include_tree::tree held;
    held.write("T/meshes/a.stl", "top");
    layered layers;
    layers.memory({part()});
    const attempt made = layers.load(top_on_disk(held));

    REQUIRE(mesh_of(held, made.loaded, "a") == "T/meshes/a.stl");
    REQUIRE(warns_of_place(made));
    CHECK(says(made, "'p/urdf/part.xacro'"));
    CHECK(names(made.records.front(), std::filesystem::canonical(held.root() / "T/meshes/a.stl")));
    CHECK(made.loaded->claims == meios::all_claims);
}

TEST_CASE("a mesh both the serving layer and the top-level document's directory hold is the layer's, with one warning", "[urdf][load][mesh][source][served]")
{
    const include_tree::tree held;
    held.write("T/meshes/a.stl", "top");
    layered layers;
    layers.memory({part(), {"p", "urdf/meshes/a.stl", "layer"}});
    const attempt made = layers.load(top_on_disk(held));

    REQUIRE(mesh_bytes(made, "a") == "layer");
    REQUIRE(warns_of_place(made));
    CHECK(says(made, "using 'p/urdf/meshes/a.stl', not '"));
}

TEST_CASE("a mesh neither place holds is one refusal naming the package and the top-level directory", "[urdf][load][mesh][source][served]")
{
    const include_tree::tree held;
    layered layers;
    layers.memory({part()});
    const attempt made = layers.load(top_on_disk(held));

    CHECK_FALSE(made.loaded.has_value());
    REQUIRE(only(made, meios::level::error, meios::diagnostic_code::unresolved_asset));
    CHECK(says(made, "'urdf' of the package 'p'"));
    CHECK(names(made.records.front(), "'" + (held.root() / "T").string() + "'"));

    meios::urdf_load_options lenient;
    lenient.on_missing = meios::missing_asset::warn;
    CHECK(only(layers.load(top_on_disk(held), lenient), meios::level::warn, meios::diagnostic_code::unresolved_asset));
}

TEST_CASE("a mesh climbing out of the package that served its file refuses though a layer and the disk hold it", "[urdf][load][mesh][source][served][containment]")
{
    const include_tree::tree held;
    held.write("q/a.stl", "disk");
    layered layers;
    layers.memory({part("../../q/a.stl"), {"q", "a.stl", "layer"}});
    const std::filesystem::path top = held.write("T/a/top.xacro", include_tree::robot(include_tree::include("package://p/urdf/part.xacro")));
    const attempt made              = layers.load(top);

    CHECK_FALSE(made.loaded.has_value());
    REQUIRE(only(made, meios::level::error, meios::diagnostic_code::uncontained_asset));
    CHECK(says(made, "leaves the package 'p'"));
}

TEST_CASE("a mesh only another layer holds beside the included file is not used", "[urdf][load][mesh][source][served]")
{
    const include_tree::tree held;
    layered layers;
    layers.memory({{"p", "urdf/meshes/a.stl", "decoy"}}).memory({part()});
    const attempt made = layers.load(top_on_disk(held));

    CHECK_FALSE(made.loaded.has_value());
    CHECK(only(made, meios::level::error, meios::diagnostic_code::unresolved_asset));
}

TEST_CASE("a texture of an included file served as bytes follows the rules of a mesh", "[urdf][load][texture][source][served]")
{
    const include_tree::tree held;
    held.write("T/t/fallback.png", "top");
    const std::filesystem::path top = top_on_disk(held);
    layered serving;
    serving.memory({{"p", "urdf/t/decoyed.png", "decoy"}, {"q", "a.png", "other"}}).memory({textured("../t/a.png"), {"p", "t/a.png", "layer"}});
    CHECK(texture_bytes(serving.load(top)) == "layer");

    layered lacking;
    lacking.memory({textured("t/fallback.png")});
    const attempt fallen = lacking.load(top);
    CHECK(texture_bytes(fallen) == "top");
    CHECK(warns_of_place(fallen));

    layered decoyed;
    decoyed.memory({{"p", "urdf/t/decoyed.png", "decoy"}}).memory({textured("t/decoyed.png")});
    CHECK(only(decoyed.load(top), meios::level::error, meios::diagnostic_code::unresolved_asset));

    layered climbing;
    climbing.memory({textured("../../q/a.png"), {"q", "a.png", "other"}});
    CHECK(only(climbing.load(top), meios::level::error, meios::diagnostic_code::uncontained_asset));
}

TEST_CASE("a find's text under a climbing relative root resolves from a file served as bytes", "[urdf][load][mesh][source][served]")
{
    const include_tree::tree held;
    held.write("ws/q/meshes/a.stl", "granted");
    std::filesystem::create_directories(held.root() / "run/here");
    const include_tree::working_directory here(held.root() / "run/here");
    layered layers;
    layers.memory({part("$(find q)/meshes/a.stl")}).directory("../../ws");

    for(const attempt &made : {layers.load(top_on_disk(held)), layers.load(meios::served_reference{"p", "urdf/part.xacro"})})
    {
        CHECK(mesh_bytes(made, "a") == "granted");
        CHECK(made.records.empty());
    }
}
