#include "xacro_include_tree.h"
#include "bundle_closure_probe.h"
#include "load_beside_root_fixture.h"

#include <meios/io.h>
#include <meios/urdf.h>
#include <meios/bundle.h>

#include <meios/diagnostic/capturing_log_sink.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <variant>
#include <algorithm>
#include <filesystem>
#include <string_view>

using beside_root_fixture::rooted;
using beside_root_fixture::load_outcome;

namespace
{

std::string mesh_visual(std::string_view uri)
{
    return "<visual><geometry><mesh filename=\"" + std::string(uri) + "\"/></geometry></visual>";
}

std::size_t occurrences(std::string_view text, std::string_view wanted)
{
    std::size_t count = 0;
    for(std::size_t at = text.find(wanted); at != std::string_view::npos; at = text.find(wanted, at + wanted.size()))
        ++count;
    return count;
}

// The bytes of every resolved visual mesh; one left unresolved gives an empty text.
std::vector<std::string> mesh_bytes(const load_outcome &loaded)
{
    std::vector<std::string> out;
    for(const meios::visual<> &shown : loaded->robot.links.front().visuals)
    {
        const auto &shape = std::get<meios::mesh<>>(shown.geom.shape);
        out.push_back(shape.resolved_path ? include_tree::read_file(*shape.resolved_path) : std::string{});
    }
    return out;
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
    const std::string body                     = "<link name=\"base\">" + mesh_visual("model://p/meshes/m.stl") + mesh_visual("package://p/meshes/m.stl") + "</link>";
    const std::filesystem::path document       = held.write("doc/robot.urdf", include_tree::robot(body));
    const load_outcome loaded                  = meios::load(document, rooted(held));
    REQUIRE(loaded.has_value());

    meios::log_sink silent;
    meios::source_stack sources;
    meios::scanner_registry registry;
    meios::emit_result out{meios::emit_status::ok, 0, 0};
    const std::filesystem::path bundle   = held.root() / "out" / "bun";
    const meios::asset_manifest manifest = meios::bundle_to_folder(loaded->robot, sources, registry, {bundle, "bun", meios::collision_options{false}, false}, out, silent);
    REQUIRE(out.status == meios::emit_status::ok);
    REQUIRE(manifest.entries.size() == 1);
    CHECK(manifest.entries.front().dest_relative == "meshes/p/meshes/m.stl");

    const std::string written = include_tree::read_file(bundle / "bun.urdf");
    CHECK(occurrences(written, "\"package://bun/meshes/p/meshes/m.stl\"") == 2);
    CHECK(occurrences(written, "model://") == 0);
    meios::load_options bundled;
    bundled.package_roots       = {held.root() / "out"};
    const load_outcome reloaded = meios::load(bundle / "bun.urdf", bundled);
    REQUIRE(reloaded.has_value());
    CHECK(mesh_bytes(reloaded) == std::vector<std::string>{solid, solid});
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
