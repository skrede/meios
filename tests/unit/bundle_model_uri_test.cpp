#include "xacro_include_tree.h"
#include "bundle_closure_probe.h"
#include "bundle_reload_fixture.h"

#include <meios/io.h>
#include <meios/bundle.h>

#include <meios/diagnostic/capturing_log_sink.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <algorithm>
#include <filesystem>
#include <string_view>

using bundle_reload::meshes;
using bundle_reload::mesh_bytes;
using bundle_reload::round_trip;
using bundle_reload::bundle_and_load;

namespace
{

std::size_t occurrences(std::string_view text, std::string_view wanted)
{
    std::size_t count = 0;
    for(std::size_t at = text.find(wanted); at != std::string_view::npos; at = text.find(wanted, at + wanted.size()))
        ++count;
    return count;
}

struct followed_child
{
    followed_child(const include_tree::tree &held, const std::string &child)
            : silent()
            , log(silent)
            , sources(meios::directory_source{held.root(), log})
            , builder("bun", meios::collision_options{false}, sources, log)
    {
        int dispatches = 0;
        meios::scanner_registry registry;
        registry.register_scanner("obj", meios::scanner_handle{asset_probe::child_scanner{{child}, dispatches}});
        const std::filesystem::path parent = held.write("ur5/meshes/base.obj", "");
        builder.add_reference(meios::reference_record{"package://ur5/meshes/base.obj", parent.string(), false});
        builder.close_over(registry);
    }

    meios::log_sink silent;
    meios::capturing_log_sink log;
    meios::source_stack sources;
    meios::manifest_builder builder;
};

}

TEST_CASE("a model reference bundles as its package spelling does, and the bundle loads to the same bytes", "[bundle][load][mesh]")
{
    const include_tree::tree held;
    const std::string solid = "solid m\nendsolid m\n";
    held.write("root/p/meshes/m.stl", solid);

    const round_trip trip = bundle_and_load(held, meshes({"model://p/meshes/m.stl", "package://p/meshes/m.stl"}));

    REQUIRE(trip.out.status == meios::emit_status::ok);
    REQUIRE(trip.manifest.entries.size() == 1);
    CHECK(trip.manifest.entries.front().dest_relative == "meshes/p/meshes/m.stl");
    const std::string written = include_tree::read_file(held.root() / "out/bun/bun.urdf");
    CHECK(occurrences(written, "\"package://bun/meshes/p/meshes/m.stl\"") == 2);
    CHECK(occurrences(written, "model://") == 0);
    REQUIRE(trip.reloaded.has_value());
    CHECK(mesh_bytes(trip.reloaded) == std::vector<std::string>{solid, solid});
}

TEST_CASE("a model reference inside a mesh file is resolved through the sources and copied", "[bundle][closure]")
{
    const include_tree::tree held;
    held.write("ur5/materials/wood.mtl", "newmtl wood\n");
    const followed_child followed(held, "model://ur5/materials/wood.mtl");

    const meios::asset_manifest &manifest = followed.builder.manifest();
    REQUIRE(manifest.entries.size() == 2);
    CHECK(manifest.entries.back().dest_relative == "meshes/ur5/materials/wood.mtl");
    CHECK(manifest.unresolved.empty());
    CHECK(followed.builder.status() == meios::emit_status::ok);
}

TEST_CASE("a malformed reference inside a mesh file is reported with the scheme it was written with", "[bundle][closure]")
{
    for(const std::string child : {"model://ur5", "package://ur5"})
    {
        INFO(child);
        const include_tree::tree held;
        const followed_child followed(held, child);

        CHECK(followed.builder.status() == meios::emit_status::malformed_reference);
        const std::string wanted = "malformed " + child.substr(0, child.find("ur5")) + " reference '" + child + "'";
        CHECK(std::ranges::any_of(followed.log.records(), [&](const meios::captured_diagnostic &one) { return one.message == wanted; }));
    }
}
