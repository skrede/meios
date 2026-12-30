#include "xacro_include_tree.h"
#include "flatten_rebased_fixture.h"
#include "load_asset_origin_fixture.h"
#include "load_asset_places_fixture.h"
#include "load_served_document_fixture.h"

#include <meios/io.h>
#include <meios/urdf.h>
#include <meios/bundle.h>

#include <meios/diagnostic/level.h>
#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/diagnostic_code.h>
#include <meios/diagnostic/source_location.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <filesystem>
#include <string_view>

using asset_origin_fixture::mesh;
using asset_origin_fixture::link_of;
using asset_origin_fixture::joined_to;
using asset_origin_fixture::under_root;
using asset_places_fixture::only;
using asset_places_fixture::noted;
using asset_places_fixture::attempt;
using asset_places_fixture::load_noted;
using asset_places_fixture::warns_of_place;
using served_document_fixture::layered;
using flatten_rebased_fixture::contents;
using flatten_rebased_fixture::reference;
using flatten_rebased_fixture::references;
using flatten_rebased_fixture::reloads_as;
using flatten_rebased_fixture::round_trip;
using flatten_rebased_fixture::flatten_and_load_with;

namespace
{

const std::vector<std::string> every_mesh{"top", "base", "left", "arm", "flange", "tool"};
const std::vector<std::string> every_text{
        "meshes/top.stl", "model://arm/meshes/base.stl", "parts/meshes/left.stl", "package://arm/meshes/arm.stl", "package://arm/meshes/flange.stl", "package://tool/meshes/tool.stl"};

std::string top_naming(std::string_view shared)
{
    std::string body = link_of("top", mesh("meshes/top.stl")) + link_of("base", mesh(shared));
    body += include_tree::include("parts/left.xacro") + include_tree::include("$(find arm)/urdf/arm.xacro");
    body += "<xacro:flange/>" + include_tree::include("package://tool/urdf/tool.xacro");
    for(const std::string child : {"base", "left", "arm", "flange", "tool"})
        body += joined_to("top", child);
    return include_tree::robot(body);
}

// The robot's own package under one root and the arm's under another. The working directory `elsewhere/here` holds a file
// under each relative path the description writes.
std::filesystem::path assembled(const include_tree::tree &held, std::string_view shared = "model://arm/meshes/base.stl")
{
    const std::string flange = "<xacro:macro name=\"flange\">" + link_of("flange", mesh("../meshes/flange.stl")) + "</xacro:macro>";
    held.write("vendor/arm/urdf/arm.xacro", include_tree::robot(link_of("arm", mesh("../meshes/arm.stl")) + flange));
    for(const std::string name : {"base", "arm", "flange"})
        held.write("vendor/arm/meshes/" + name + ".stl", name);
    for(const std::string stray : {"here/meshes/top.stl", "here/meshes/left.stl", "here/parts/meshes/left.stl", "meshes/arm.stl", "meshes/flange.stl", "meshes/tool.stl"})
        held.write("elsewhere/" + stray, "stray");

    held.write("ws/robot/urdf/meshes/top.stl", "top");
    held.write("ws/robot/urdf/parts/meshes/left.stl", "left");
    held.write("ws/robot/urdf/parts/left.xacro", include_tree::robot(link_of("left", mesh("meshes/left.stl"))));
    return held.write("ws/robot/urdf/top.xacro", top_naming(shared));
}

void move_left_mesh_beside_the_top(const include_tree::tree &held)
{
    std::filesystem::rename(held.root() / "ws/robot/urdf/parts/meshes/left.stl", held.root() / "ws/robot/urdf/meshes/left.stl");
}

layered &stacked(layered &layers, const include_tree::tree &held)
{
    const std::string tool = include_tree::robot(link_of("tool", mesh("../meshes/tool.stl")));
    return layers.memory({{"tool", "urdf/tool.xacro", tool}, {"tool", "meshes/tool.stl", "tool"}}).directory(held.root() / "ws").directory(held.root() / "vendor");
}

struct observed
{
    std::vector<reference> assets;
    std::vector<std::string> records;

    bool operator==(const observed &) const = default;
};

// A stack of its own per load, so no copy an earlier load left behind can answer. A copy in the memory layer's temporary
// directory has another path each time and is compared by its bytes.
observed observed_from(const include_tree::tree &held, const std::string &working, const std::filesystem::path &top)
{
    const include_tree::working_directory here(held.root() / working);
    layered layers;
    const attempt made = stacked(layers, held).load(top);
    observed seen{references(made), {}};
    for(reference &one : seen.assets)
        if(const std::string placed = under_root(held, one.file); placed.starts_with(".."))
            one.file = "served: " + include_tree::read_file(one.file);
    for(const noted &record : made.records)
        seen.records.push_back(meios::to_string(record.loc) + ' ' + std::string(meios::to_string(record.code)) + ' ' + record.message);
    return seen;
}

attempt load_from_elsewhere(const include_tree::tree &held, const std::filesystem::path &top)
{
    const include_tree::working_directory here(held.root() / "elsewhere/here");
    layered layers;
    return stacked(layers, held).load(top);
}

}

TEST_CASE("an assembled description gives the same files, texts and records from any working directory", "[urdf][load][mesh]")
{
    const include_tree::tree held;
    const std::filesystem::path top = assembled(held);

    const observed beside = observed_from(held, "ws/robot/urdf", top);
    CHECK(beside.assets.size() == every_mesh.size());
    CHECK(beside.records.empty());
    CHECK(observed_from(held, "elsewhere/here", top) == beside);

    move_left_mesh_beside_the_top(held);
    const observed fallen_back = observed_from(held, "ws/robot/urdf", top);
    CHECK(fallen_back.records.size() == 1);
    CHECK(observed_from(held, "elsewhere/here", top) == fallen_back);
}

TEST_CASE("an assembled description flattens to a text that loads the same files", "[urdf][load][flatten][mesh]")
{
    const include_tree::tree held;
    layered layers;
    stacked(layers, held);
    const round_trip trip = flatten_and_load_with(assembled(held), [&](const std::filesystem::path &document) { return layers.load(document); });

    reloads_as(trip, every_text);
    CHECK(contents(trip.first) == every_mesh);
}

TEST_CASE("an assembled description bundles to a folder that loads alone with the same bytes", "[urdf][load][bundle][mesh]")
{
    const include_tree::tree held;
    layered layers;
    const attempt made = stacked(layers, held).load(assembled(held));
    REQUIRE(contents(made) == every_mesh);

    meios::log_sink silent;
    meios::scanner_registry registry;
    meios::emit_result out{meios::emit_status::ok, 0, 0};
    const std::filesystem::path bundle = held.root() / "out/bun";
    meios::bundle_to_folder(made.loaded->robot, layers.sources(), registry, {bundle, "bun", meios::collision_options{false}, false}, out, silent);
    CHECK(out.status == meios::emit_status::ok);

    meios::urdf_load_options alone;
    alone.package_roots = {held.root() / "out"};
    const attempt again = load_noted(bundle / "bun.urdf", alone);
    CHECK(contents(again) == every_mesh);
    CHECK(again.records.empty());
}

TEST_CASE("a mesh of an assembled description falls back to the top-level document's directory and never to the working one", "[urdf][load][mesh]")
{
    const include_tree::tree held;
    const std::filesystem::path top = assembled(held);
    move_left_mesh_beside_the_top(held);
    CHECK(warns_of_place(load_from_elsewhere(held, top)));

    std::filesystem::remove(held.root() / "ws/robot/urdf/meshes/left.stl");
    const attempt refused = load_from_elsewhere(held, top);
    REQUIRE(only(refused, meios::level::error, meios::diagnostic_code::unresolved_asset));
    CHECK(refused.records.front().loc.line > 0);
    CHECK_FALSE(refused.loaded.has_value());
}

TEST_CASE("a model reference of an assembled description that no layer serves is refused where it is written", "[urdf][load][mesh]")
{
    const include_tree::tree held;
    const attempt refused = load_from_elsewhere(held, assembled(held, "model://absent/x.stl"));

    REQUIRE(only(refused, meios::level::error, meios::diagnostic_code::unresolved_asset));
    CHECK(refused.records.front().loc.line > 0);
    CHECK_FALSE(refused.loaded.has_value());
}
