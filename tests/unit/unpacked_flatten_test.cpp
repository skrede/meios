#include "xacro_include_tree.h"
#include "unpacked_layer_fixture.h"
#include "flatten_rebased_fixture.h"
#include "load_asset_origin_fixture.h"
#include "load_asset_places_fixture.h"
#include "load_served_document_fixture.h"

#include <meios/urdf.h>

#include <meios/io/served_reference.h>

#include <meios/diagnostic/missing_asset.h>
#include <meios/diagnostic/diagnostic_code.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <utility>
#include <algorithm>
#include <filesystem>
#include <string_view>

using unpacked_layer_fixture::entry;
using unpacked_layer_fixture::layer;
using unpacked_layer_fixture::shelf;
using flatten_rebased_fixture::texts;
using flatten_rebased_fixture::contents;
using flatten_rebased_fixture::reloads_as;
using flatten_rebased_fixture::round_trip;
using served_document_fixture::layered;
using served_document_fixture::writing;

namespace
{

const std::vector<entry> packages{{"a/meshes/x.stl", "a mesh", shelf::listed},
                                  {"a/meshes/x y.stl", "a blank", shelf::listed},
                                  {"a/parts/part.xacro", writing("../meshes/x.stl"), shelf::listed},
                                  {"b/meshes/x.stl", "b mesh", shelf::listed}};

meios::urdf_load_options tolerant()
{
    meios::urdf_load_options opts;
    opts.on_missing = meios::missing_asset::warn;
    return opts;
}

round_trip flatten_and_load(layered &layers, const std::filesystem::path &top, const meios::urdf_load_options &opts = {})
{
    return flatten_rebased_fixture::flatten_and_load_with(top, [&](const std::filesystem::path &document) { return layers.load(document, opts); });
}

round_trip over_packages(const include_tree::tree &held, const std::string &document, const meios::urdf_load_options &opts = {})
{
    layered layers;
    layers.source(layer(held, packages));
    return flatten_and_load(layers, held.write("doc/top.xacro", document), opts);
}

// A drive needs a slash between the host and itself.
std::string on_local_host(const include_tree::tree &held)
{
    const std::string root = unpacked_layer_fixture::unpacked_root(held).generic_string();
    return std::string("file://localhost") + (root.starts_with('/') ? "" : "/");
}

std::string textured(std::string_view filename)
{
    return include_tree::robot("<material name=\"wood\"><texture filename=\"" + std::string(filename) + "\"/></material><link name=\"a\"/>");
}

}

TEST_CASE("a mesh or a texture named by a path below an unpacked tree is carried by its package", "[urdf][flatten][mesh][source]")
{
    const include_tree::tree held;
    const std::string own = "package://a/meshes/x.stl";
    const std::vector<std::pair<std::string, std::string>> rows{{"$(find a)/meshes/x.stl", own},
                                                                {"$(find a)//meshes/./x.stl", own},
                                                                {"file://$(find a)/meshes/x.stl", own},
                                                                {on_local_host(held) + "$(find a)/meshes/x.stl", own},
                                                                {"file://$(find a)/meshes/x%20y.stl", "package://a/meshes/x y.stl"},
                                                                {"$(find a)/../b/meshes/x.stl", "package://b/meshes/x.stl"},
                                                                {"$(find a)/meshes/../../b/meshes/x.stl", "package://b/meshes/x.stl"}};
    for(const auto &[written, carried] : rows)
    {
        INFO(written);
        reloads_as(over_packages(held, writing(written)), {carried});
        reloads_as(over_packages(held, textured(written)), {carried});
    }
}

TEST_CASE("a file no unpacked tree holds is carried by its package too, and is missing again on reload", "[urdf][flatten][mesh][source]")
{
    const include_tree::tree held;
    const std::vector<std::pair<std::string, std::string>> rows{
            {"$(find a)/meshes/none.stl", "package://a/meshes/none.stl"}, {"$(find a)", "package://a/."}, {"$(find a)/", "package://a/."}};
    for(const auto &[written, carried] : rows)
    {
        INFO(written);
        const round_trip trip = over_packages(held, writing(written), tolerant());
        CHECK(texts(trip.first) == std::vector<std::string>{carried});
        CHECK(asset_places_fixture::only(trip.again, meios::level::warn, meios::diagnostic_code::unresolved_asset));
        CHECK(flatten_rebased_fixture::references(trip.again) == flatten_rebased_fixture::references(trip.first));
        CHECK_FALSE(flatten_rebased_fixture::names_a_temporary_directory(trip.text));
    }
}

TEST_CASE("a mesh an included file of an unpacked package writes is not reached by climbing through its tree", "[urdf][flatten][mesh][source]")
{
    const include_tree::tree held;
    for(const std::string part : {"$(find a)/parts/part.xacro", "package://a/parts/part.xacro", "$(find b)/../a/parts/part.xacro"})
    {
        INFO(part);
        reloads_as(over_packages(held, include_tree::robot(include_tree::include(part))), {"package://a/meshes/x.stl"});
    }
}

TEST_CASE("a mesh on disk is not reached by climbing out of the unpacked tree its top-level document lies in", "[urdf][flatten][mesh][source]")
{
    const include_tree::tree held;
    held.write("ws/q/part.xacro", writing("x.stl"));
    std::filesystem::create_directories(held.root() / "ws/q/sub");
    const std::filesystem::path mesh = held.write("ws/q/x.stl", "disk");
    std::vector<entry> entries       = packages;
    entries.push_back({"a/urdf/top.xacro", include_tree::robot(include_tree::include("$(find q)/sub/../part.xacro")), shelf::listed});
    layered layers;
    layers.source(layer(held, entries)).directory(held.root() / "ws");

    const asset_places_fixture::attempt made = layers.load(meios::served_reference{"a", "urdf/top.xacro"});
    CHECK(made.records.empty());
    CHECK(texts(made) == std::vector<std::string>{std::filesystem::canonical(mesh).generic_string()});
}

TEST_CASE("a package reference another layer answers with another file is carried with a warning", "[urdf][flatten][mesh][source]")
{
    const include_tree::tree held;
    for(const std::string &document : {writing("$(find a)/meshes/x.stl"), include_tree::robot(include_tree::include("$(find a)/parts/part.xacro"))})
    {
        layered layers;
        layers.memory({{"a", "meshes/x.stl", "above"}}).source(layer(held, packages));
        const asset_places_fixture::attempt made = layers.load(held.write("doc/top.xacro", document));
        REQUIRE(asset_places_fixture::warns_of_place(made));
        CHECK(made.records.front().loc.line > 0);
        CHECK(texts(made) == std::vector<std::string>{"package://a/meshes/x.stl"});
        CHECK(contents(made) == std::vector<std::string>{"a mesh"});
    }
}

TEST_CASE("a package reference and a path outside every unpacked tree are carried as written", "[urdf][flatten][mesh][source]")
{
    const include_tree::tree held;
    const std::string outside = std::filesystem::canonical(held.write("doc/y.stl", "disk").parent_path()).generic_string() + "/y.stl";
    for(const std::string &written : {std::string("package://a/meshes/x.stl"), std::string("package://a/meshes/../meshes/x.stl"), outside, "file://" + outside})
        CHECK(texts(over_packages(held, writing(written)).again) == std::vector<std::string>{written});
}
