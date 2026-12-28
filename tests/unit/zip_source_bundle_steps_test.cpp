#include "xacro_include_tree.h"
#include "zip_source_fixture.h"
#include "zip_source_flatten_fixture.h"
#include "load_asset_places_fixture.h"
#include "load_served_document_fixture.h"

#include <meios/urdf.h>
#include <meios/bundle.h>

#include <meios/io/served_reference.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <filesystem>

using include_tree::robot;
using zip_source_fixture::entry;
using asset_origin_fixture::mesh;
using asset_origin_fixture::link_of;
using asset_origin_fixture::joined_to;
using asset_places_fixture::attempt;
using served_document_fixture::layered;
using served_document_fixture::mesh_bytes;

namespace
{

const std::vector<std::string> stepped{"$(dirname)/../meshes/base.stl", "file://$(dirname)/../meshes/base.stl", "$(find arm)/urdf/../meshes/base.stl",
                                       "${xacro.abs_filename('../meshes/base.stl')}"};

std::string alone(const std::string &filename)
{
    return robot(link_of("base", mesh(filename)));
}

std::string beside_another(const std::string &filename)
{
    return robot(link_of("base", mesh(filename)) + link_of("tool", mesh("package://arm/meshes/tool.stl")) + joined_to("base", "tool"));
}

std::vector<entry> archive_of(const std::string &document)
{
    return {{"arm/urdf/arm.xacro", document}, {"arm/meshes/base.stl", "base mesh"}, {"arm/meshes/tool.stl", "tool mesh"}};
}

void holds_base(const attempt &again)
{
    CHECK(again.records.empty());
    CHECK(mesh_bytes(again, "base") == "base mesh");
}

void bundles_to_folder(zip_flatten_fixture::packages &from, const meios::model<> &robot)
{
    meios::scanner_registry registry;
    meios::emit_result out{};
    meios::bundle_to_folder(robot, from.stack.sources(), registry, {from.held.root() / "out/bot", "bot", {false}, false}, out, from.stack.log());
    CHECK(out.status == meios::emit_status::ok);
    layered again;
    again.directory(from.held.root() / "out");
    holds_base(again.load(from.held.root() / "out/bot/bot.urdf"));
}

#ifdef MEIOS_TEST_ARCHIVE_ZIP
void bundles_to_zip(zip_flatten_fixture::packages &from, const meios::model<> &robot)
{
    const std::filesystem::path archive = from.held.root() / "bot.zip";
    meios::scanner_registry registry;
    meios::emit_result out{};
    meios::bundle_to_zip(robot, from.stack.sources(), registry, {archive, "bot", {false}, 6, false}, out, from.stack.log());
    CHECK(out.status == meios::emit_status::ok);
    layered again;
    again.source(meios::zip_source{meios::zip_input::file(archive), meios::zip_layout::one_package("bot"), again.log()});
    holds_base(again.load(meios::served_reference{"bot", "bot.urdf"}));
}
#endif

}

TEST_CASE("a mesh a zip's document names by steps out of its own folder is in the bundle and found there again", "[io][zip][bundle]")
{
    for(const std::string &filename : stepped)
        for(const std::string &document : {alone(filename), beside_another(filename)})
        {
            CAPTURE(filename, document);
            zip_flatten_fixture::packages from(archive_of(document), true);
            const meios::load_result first = from.load();
            bundles_to_folder(from, first.robot);
#ifdef MEIOS_TEST_ARCHIVE_ZIP
            bundles_to_zip(from, first.robot);
#endif
        }
}

TEST_CASE("a mesh a zip's document names by steps out of its own folder is flattened by its place in the package", "[io][zip][flatten]")
{
    for(const std::string &filename : stepped)
    {
        CAPTURE(filename);
        zip_flatten_fixture::packages from(archive_of(alone(filename)), true);
        const std::string text = zip_flatten_fixture::flattened_alone(from.load().robot).text;
        CHECK(zip_flatten_fixture::holds(text, "\"package://arm/meshes/base.stl\""));
        CHECK(mesh_bytes(from.stack.load(from.held.write("elsewhere/flat.urdf", text)), "base") == "base mesh");
    }
}
