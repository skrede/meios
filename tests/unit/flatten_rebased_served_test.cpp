#include "xacro_include_tree.h"
#include "flatten_rebased_fixture.h"
#include "load_asset_origin_fixture.h"
#include "load_asset_places_fixture.h"
#include "load_served_document_fixture.h"

#include <meios/urdf.h>

#include <meios/io/package_source.h>
#include <meios/io/resolved_asset.h>
#include <meios/io/served_reference.h>

#include <meios/diagnostic/level.h>
#include <meios/diagnostic/diagnostic_code.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <optional>
#include <filesystem>
#include <string_view>

using asset_places_fixture::only;
using asset_places_fixture::names;
using asset_places_fixture::attempt;
using asset_places_fixture::warns_of_place;
using served_document_fixture::entry;
using served_document_fixture::layered;
using served_document_fixture::writing;
using served_document_fixture::written;
using flatten_rebased_fixture::texts;
using flatten_rebased_fixture::contents;
using flatten_rebased_fixture::flattened;
using flatten_rebased_fixture::reloads_as;
using flatten_rebased_fixture::round_trip;
using flatten_rebased_fixture::flatten_and_load_with;
using flatten_rebased_fixture::names_a_temporary_directory;

namespace
{

std::filesystem::path top_including(const include_tree::tree &held, std::string_view included, const std::string &at = "T/top.xacro")
{
    return held.write(at, include_tree::robot(include_tree::include(included)));
}

round_trip flatten_and_load(layered &layers, const std::filesystem::path &top)
{
    return flatten_and_load_with(top, [&](const std::filesystem::path &document) { return layers.load(document); });
}

// A document its layer serves as bytes is flattened, and the text loaded from another layer that holds it in its place.
void reloads_from_a_layer(const std::vector<entry> &entries, const std::string &expected)
{
    layered first;
    const attempt made = first.memory(entries).load(meios::served_reference{"p", "urdf/top.xacro"});
    CHECK(texts(made) == std::vector<std::string>{expected});

    std::vector<entry> held = entries;
    held.push_back({"p", "urdf/flat.urdf", flattened(made)});
    CHECK_FALSE(names_a_temporary_directory(held.back().bytes));
    layered second;
    const attempt again = second.memory(held).load(meios::served_reference{"p", "urdf/flat.urdf"});
    CHECK(again.records.empty());
    CHECK(contents(again) == contents(made));
}

// Joins two directories under one package and states neither, so only the layer itself leads to the second one's files.
struct overlay
{
    std::filesystem::path upper;
    std::filesystem::path lower;

    static meios::capability_descriptor capabilities()
    {
        return {meios::source_kind::directory, false};
    }

    std::optional<std::filesystem::path> path_of(std::string_view package, std::string_view relative) const
    {
        if(package != "o")
            return std::nullopt;
        for(const std::filesystem::path &root : {upper, lower})
            if(std::filesystem::exists(root / relative))
                return std::filesystem::canonical(root / relative);
        return std::nullopt;
    }

    std::optional<meios::resolved_asset> locate(std::string_view package, std::string_view relative) const
    {
        const std::optional<std::filesystem::path> file = path_of(package, relative);
        return file ? std::optional{meios::resolved_asset{*file, file->parent_path(), std::string(relative)}} : std::nullopt;
    }
};

}

TEST_CASE("a mesh of an included file served as bytes is flattened to a package reference", "[urdf][flatten][mesh][served]")
{
    const include_tree::tree held;
    layered layers;
    layers.memory({{"p", "urdf/part.xacro", writing("../meshes/a.stl")}, {"p", "meshes/a.stl", "layer"}});

    reloads_as(flatten_and_load(layers, top_including(held, "package://p/urdf/part.xacro")), {"package://p/meshes/a.stl"});
}

TEST_CASE("a mesh served as bytes under a layer holding another file of its name is flattened with a warning", "[urdf][flatten][mesh][served]")
{
    const include_tree::tree held;
    layered layers;
    layers.memory({{"p", "meshes/a.stl", "above"}}).memory({{"p", "urdf/part.xacro", writing("../meshes/a.stl")}, {"p", "meshes/a.stl", "below"}});
    const round_trip trip = flatten_and_load(layers, top_including(held, "package://p/urdf/part.xacro"));

    REQUIRE(warns_of_place(trip.first));
    CHECK(names(trip.first.records.front(), "'package://p/meshes/a.stl'"));
    CHECK(trip.first.records.front().loc.line > 0);
    CHECK(contents(trip.first) == std::vector<std::string>{"below"});
    CHECK(texts(trip.first) == std::vector<std::string>{"package://p/meshes/a.stl"});
    CHECK_FALSE(names_a_temporary_directory(trip.text));

    // A root that admits the layer's scratch directory would let a reload read the copy, for as long as it exists.
    meios::urdf_load_options admitting;
    admitting.package_roots = {std::filesystem::temp_directory_path()};
    CHECK(texts(layers.load(held.root() / "T/top.xacro", admitting)) == std::vector<std::string>{"package://p/meshes/a.stl"});
}

TEST_CASE("a description served as bytes is flattened so that a layer holding the text serves the same meshes", "[urdf][flatten][mesh][served]")
{
    const std::string beside = include_tree::robot(include_tree::include("../parts/part.xacro"));
    reloads_from_a_layer({{"p", "urdf/top.xacro", beside}, {"p", "parts/part.xacro", writing("meshes/a.stl")}, {"p", "parts/meshes/a.stl", "part"}, {"p", "urdf/meshes/a.stl", "decoy"}},
                         "../parts/meshes/a.stl");

    const std::string across = include_tree::robot(include_tree::include("package://q/part.xacro"));
    reloads_from_a_layer({{"p", "urdf/top.xacro", across}, {"q", "part.xacro", writing("a.stl")}, {"q", "a.stl", "other"}}, "package://q/a.stl");
}

TEST_CASE("a mesh in a directory layer is flattened to a package reference from a document served as bytes", "[urdf][flatten][mesh][served]")
{
    const include_tree::tree held;
    layered layers;
    layers.memory({{"p", "urdf/top.xacro", include_tree::robot(include_tree::include("package://q/part.xacro"))}});
    layers.directory(written(held, "ws", {{"q", "part.xacro", writing("a.stl")}, {"q", "a.stl", "disk"}}));
    const attempt made = layers.load(meios::served_reference{"p", "urdf/top.xacro"});

    CHECK(made.records.empty());
    CHECK(texts(made) == std::vector<std::string>{"package://q/a.stl"});
}

TEST_CASE("a path the caller's root leads is rewritten where it names another file from the top-level document", "[urdf][flatten][mesh][served]")
{
    const include_tree::tree held;
    held.write("ws/q/meshes/a.stl", "granted");
    std::filesystem::create_directories(held.root() / "run/here");
    const include_tree::working_directory here(held.root() / "run/here");
    layered layers;
    layers.memory({{"p", "urdf/part.xacro", writing("$(find q)/meshes/a.stl")}}).directory("../../ws");

    reloads_as(flatten_and_load(layers, top_including(held, "package://p/urdf/part.xacro", "doc/T/top.xacro")), {"../../ws/q/meshes/a.stl"});

    held.write("doc/ws/q/meshes/a.stl", "decoy");
    reloads_as(flatten_and_load(layers, top_including(held, "package://p/urdf/part.xacro", "doc/x/T/top.xacro")), {"../../../ws/q/meshes/a.stl"});
}

TEST_CASE("a mesh only the layer of an included file leads to is flattened to a package reference", "[urdf][flatten][mesh][served]")
{
    const include_tree::tree held;
    held.write("lower/meshes/a.stl", "lower");
    held.write("T/part.xacro", writing("meshes/a.stl"));
    held.write("upper/part.xacro", writing("meshes/a.stl"));
    for(const std::string upper : {"T", "upper"})
    {
        INFO(upper);
        layered layers;
        layers.source(overlay{held.root() / upper, held.root() / "lower"});
        reloads_as(flatten_and_load(layers, top_including(held, "package://o/part.xacro")), {"package://o/meshes/a.stl"});
    }
}

TEST_CASE("a mesh no reload may reach is flattened to its absolute path with a warning", "[urdf][flatten][mesh][served]")
{
    const include_tree::tree held;
    held.write("upper/part.xacro", writing("meshes/a.stl"));
    const std::filesystem::path file = held.write("upper/meshes/a.stl", "upper");
    std::filesystem::create_directories(held.root() / "upper/sub");
    layered layers;
    layers.source(overlay{held.root() / "upper", held.root() / "lower"});
    const round_trip trip = flatten_and_load(layers, top_including(held, "$(find o)/sub/../part.xacro"));

    REQUIRE(warns_of_place(trip.first));
    CHECK(texts(trip.first) == std::vector<std::string>{std::filesystem::canonical(file).generic_string()});
    CHECK(only(trip.again, meios::level::error, meios::diagnostic_code::uncontained_asset));
}
