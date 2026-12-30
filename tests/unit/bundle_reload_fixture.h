#ifndef HPP_GUARD_MEIOS_UNIT_BUNDLE_RELOAD_FIXTURE_H
#define HPP_GUARD_MEIOS_UNIT_BUNDLE_RELOAD_FIXTURE_H

#include "xacro_include_tree.h"
#include "load_beside_root_fixture.h"

#include <meios/io.h>
#include <meios/urdf.h>
#include <meios/bundle.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <utility>
#include <variant>
#include <filesystem>
#include <string_view>

namespace bundle_reload
{

struct round_trip
{
    meios::emit_result out;
    meios::asset_manifest manifest;
    beside_root_fixture::load_outcome loaded;
    beside_root_fixture::load_outcome reloaded;
};

inline std::string mesh_visual(std::string_view reference)
{
    return "<visual><geometry><mesh filename=\"" + std::string(reference) + "\"/></geometry></visual>";
}

inline std::string meshes(const std::vector<std::string> &references)
{
    std::string body = "<link name=\"base\">";
    for(const std::string &reference : references)
        body += mesh_visual(reference);
    return include_tree::robot(body + "</link>");
}

// The bundle is loaded with its parent directory as the only package root, so no original file can answer for a copy.
inline round_trip bundle_and_load(const include_tree::tree &held, const std::string &document)
{
    const std::filesystem::path top = held.write("root/urdf/top.urdf", document);
    beside_root_fixture::load_outcome loaded = meios::load_urdf(top, beside_root_fixture::rooted(held));
    REQUIRE(loaded.has_value());

    meios::log_sink silent;
    meios::source_stack sources;
    meios::scanner_registry registry;
    meios::emit_result out{meios::emit_status::ok, 0, 0};
    const std::filesystem::path bundle = held.root() / "out" / "bun";
    meios::asset_manifest manifest     = meios::bundle_to_folder(loaded->robot, sources, registry, {bundle, "bun", meios::collision_options{false}, false}, out, silent);

    meios::urdf_load_options bundled;
    bundled.package_roots = {held.root() / "out"};
    return round_trip{out, std::move(manifest), std::move(loaded), meios::load_urdf(bundle / "bun.urdf", bundled)};
}

inline std::vector<std::string> mesh_references(const beside_root_fixture::load_outcome &loaded)
{
    std::vector<std::string> out;
    for(const meios::visual<> &shown : loaded->robot.links.front().visuals)
        out.push_back(std::get<meios::mesh<>>(shown.geom.shape).filename);
    return out;
}

// The bytes of every visual's mesh in document order; one left unresolved gives an empty text.
inline std::vector<std::string> mesh_bytes(const beside_root_fixture::load_outcome &loaded)
{
    std::vector<std::string> out;
    for(const meios::visual<> &shown : loaded->robot.links.front().visuals)
    {
        const meios::mesh<> &shape = std::get<meios::mesh<>>(shown.geom.shape);
        out.push_back(shape.resolved_path ? include_tree::read_file(*shape.resolved_path) : std::string{});
    }
    return out;
}

}

#endif
