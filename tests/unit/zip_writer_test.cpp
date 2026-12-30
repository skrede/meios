#include "zip_writer_fixture.h"

#include <meios/archive/zip_writer.h>
#include <meios/bundle.h>

#include <meios/diagnostic/capturing_log_sink.h>

#include <catch2/catch_test_macros.hpp>

#include <map>
#include <string>
#include <vector>
#include <optional>
#include <filesystem>

namespace
{

using zip_fixture::bundled;
using zip_fixture::mesh_model;
using zip_fixture::mesh_robot;
using zip_fixture::write_file;
using zip_fixture::read_archive;
using zip_fixture::scratch_root;

meios::floating_root<double> floating(const std::string &link, std::optional<meios::source_location> at)
{
    meios::floating_root<double> root{};
    root.link = link;
    root.initial.translation.z = 0.5;
    root.origin_loc = std::move(at);
    return root;
}

void check_refused(const meios::captured_diagnostic &record, const std::string &message, const meios::source_location &at)
{
    CHECK(record.code == meios::diagnostic_code::unwritable_model);
    CHECK(record.message == message);
    CHECK(record.loc.file == at.file);
    CHECK(record.loc.line == at.line);
}

}

TEST_CASE("the zip writer stores the URDF and an asset that read back", "[archive][zip]")
{
    const std::filesystem::path root = scratch_root("store");
    const std::filesystem::path archive = root / "rob.zip";
    const std::filesystem::path src = write_file(root / "src_base.stl", "MESH-BYTES");
    meios::log_sink silent;
    meios::asset_manifest manifest;
    manifest.entries.push_back(
        meios::bundle_entry{ "package://rob/meshes/rob/base.stl", src, "meshes/rob/base.stl" });

    meios::zip_writer writer(archive, silent);
    const meios::emit_result result = writer.write("rob.urdf", "<robot name=\"rob\"/>", manifest, false);

    REQUIRE(result.status == meios::emit_status::ok);
    const std::map<std::string, std::string> entries = read_archive(archive);
    REQUIRE(entries.at("rob.urdf") == "<robot name=\"rob\"/>");
    REQUIRE(entries.at("meshes/rob/base.stl") == "MESH-BYTES");
    std::filesystem::remove_all(root);
}

TEST_CASE("dry_run creates no archive and reports the same counts as a real write", "[archive][zip]")
{
    const std::filesystem::path root = scratch_root("dry");
    const std::filesystem::path archive = root / "rob.zip";
    const std::filesystem::path src = write_file(root / "src_dry.stl", "X");
    meios::log_sink silent;
    meios::asset_manifest manifest;
    manifest.entries.push_back(
        meios::bundle_entry{ "package://rob/meshes/rob/base.stl", src, "meshes/rob/base.stl" });

    meios::zip_writer writer(archive, silent);
    const meios::emit_result result = writer.write("rob.urdf", "<robot/>", manifest, true);

    REQUIRE(result.status == meios::emit_status::ok);
    REQUIRE(result.assets_seen == 1);
    REQUIRE_FALSE(std::filesystem::exists(archive));
    std::filesystem::remove_all(root);
}

TEST_CASE("bundle_to_zip mirrors bundle_to_folder over a real tree", "[archive][zip]")
{
    const std::filesystem::path root = scratch_root("real");
    const std::filesystem::path archive = root / "rob.zip";
    const std::filesystem::path src = write_file(root / "asset_base.stl", "REAL-MESH");
    meios::log_sink silent;
    meios::source_stack zip_sources;
    meios::source_stack folder_sources;
    meios::scanner_registry registry;
    const meios::tree<double> robot = mesh_robot("package://rob/meshes/base.stl", src.string());
    const meios::zip_request request{ archive, "rob", meios::collision_options{ false },
                                      meios::default_zip_compression, false };

    meios::emit_result out{ meios::emit_status::ok, 0, 0 };
    const meios::asset_manifest manifest =
        meios::bundle_to_zip(robot, zip_sources, registry, request, out, silent);

    meios::emit_result folder_out{ meios::emit_status::ok, 0, 0 };
    const meios::asset_manifest folder = meios::bundle_to_folder(
        robot, folder_sources, registry,
        { root / "folder", "rob", meios::collision_options{ false }, false }, folder_out, silent);

    REQUIRE(out.status == meios::emit_status::ok);
    REQUIRE(out.assets_seen == 1);
    REQUIRE(out.unresolved == 0);
    REQUIRE(manifest.entries.size() == folder.entries.size());
    REQUIRE(manifest.entries[0].dest_relative == folder.entries[0].dest_relative);
    REQUIRE(manifest.entries[0].rewritten_uri == folder.entries[0].rewritten_uri);

    const std::map<std::string, std::string> entries = read_archive(archive);
    REQUIRE(entries.at("rob.urdf").find("package://rob/meshes/rob/meshes/base.stl") != std::string::npos);
    REQUIRE(entries.at(manifest.entries[0].dest_relative) == "REAL-MESH");
    std::filesystem::remove_all(root);
}

TEST_CASE("bundle_to_zip drives the model overload", "[archive][zip]")
{
    const std::filesystem::path root = scratch_root("model");
    const std::filesystem::path archive = root / "rob.zip";
    const std::filesystem::path src = write_file(root / "asset_model.stl", "MODEL-MESH");
    meios::log_sink silent;
    meios::source_stack sources;
    meios::scanner_registry registry;
    const meios::model<double> robot = mesh_model("package://rob/meshes/base.stl", src.string());
    const meios::zip_request request{ archive, "rob", meios::collision_options{ false },
                                      meios::default_zip_compression, false };

    meios::emit_result out{ meios::emit_status::ok, 0, 0 };
    const meios::asset_manifest manifest =
        meios::bundle_to_zip(robot, sources, registry, request, out, silent);

    REQUIRE(out.status == meios::emit_status::ok);
    REQUIRE(manifest.entries.size() == 1);
    const std::map<std::string, std::string> entries = read_archive(archive);
    REQUIRE(entries.at(manifest.entries[0].dest_relative) == "MODEL-MESH");
    std::filesystem::remove_all(root);
}

TEST_CASE("bundle_to_zip refuses a model with floating roots and writes no archive", "[archive][zip]")
{
    const std::filesystem::path root = scratch_root("floating");
    const std::filesystem::path archive = root / "rob.zip";
    const std::filesystem::path src = write_file(root / "asset_floating.stl", "MESH");
    meios::log_sink silent;
    meios::capturing_log_sink log{ silent };
    meios::model<double> robot = mesh_model("package://rob/meshes/base.stl", src.string());
    robot.floating_roots = { floating("base", meios::source_location{ "arm.sdf", 4, 5 }), floating("cart", std::nullopt) };

    CHECK(bundled(robot, archive, log) == meios::emit_status::unwritable);
    CHECK_FALSE(std::filesystem::exists(archive));
    const std::vector<meios::captured_diagnostic> records = log.records();
    CHECK(log.errors() == 2);
    REQUIRE(records.size() == 2);
    check_refused(records[0], "link 'base' floats freely, and URDF cannot hold its place in the world", { "arm.sdf", 4, 5 });
    check_refused(records[1], "link 'cart' floats freely, and URDF cannot hold its place in the world", { "rob", 0, 0 });

    robot.floating_roots.clear();
    CHECK(bundled(robot, archive, log) == meios::emit_status::ok);
    CHECK(log.size() == 2);
    CHECK(read_archive(archive).contains("rob.urdf"));
    std::filesystem::remove_all(root);
}

TEST_CASE("bundle_to_zip refuses a closing joint, of a model with its loop and of a tree alone, and writes no archive", "[archive][zip]")
{
    const std::filesystem::path root = scratch_root("loop");
    const std::filesystem::path archive = root / "rob.zip";
    const std::string src = write_file(root / "asset_loop.stl", "MESH").string();
    meios::log_sink silent;
    meios::capturing_log_sink log{ silent };
    meios::model<double> robot = mesh_model("package://rob/meshes/base.stl", src);
    meios::tree<double> tree = mesh_robot("package://rob/meshes/base.stl", src);
    meios::joint<double> &brace = tree.joints.emplace_back();
    brace.name = "brace";
    brace.closes_loop = true;
    brace.origin_loc = meios::source_location{ "arm.sdf", 9, 5 };
    robot.joints = tree.joints;
    robot.loops.emplace_back().joint = "brace";

    CHECK(bundled(robot, archive, log) == meios::emit_status::unwritable);
    CHECK(bundled(tree, archive, log) == meios::emit_status::unwritable);
    CHECK_FALSE(std::filesystem::exists(archive));
    const std::vector<meios::captured_diagnostic> records = log.records();
    CHECK(log.errors() == 2);
    REQUIRE(records.size() == 2);
    for(const meios::captured_diagnostic &one : records)
        check_refused(one, "joint 'brace' closes a loop, and URDF cannot hold one", { "arm.sdf", 9, 5 });

    robot.joints.clear();
    robot.loops.clear();
    CHECK(bundled(robot, archive, log) == meios::emit_status::ok);
    CHECK(log.size() == 2);
    CHECK(read_archive(archive).contains("rob.urdf"));
    std::filesystem::remove_all(root);
}
