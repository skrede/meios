#include "record_leaves.h"
#include "xacro_include_tree.h"
#include "zip_source_fixture.h"
#include "load_asset_places_fixture.h"
#include "load_served_document_fixture.h"

#include <meios/urdf.h>
#include <meios/bundle.h>
#include <meios/archive/zip_writer.h>

#include <meios/source_zip/zip_input.h>
#include <meios/source_zip/zip_layout.h>
#include <meios/source_zip/zip_source.h>

#include <meios/io/served_reference.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <filesystem>

using record_leaves::leaf;
using record_leaves::leaf_kind;
using asset_origin_fixture::mesh;
using asset_origin_fixture::link_of;
using asset_places_fixture::attempt;
using served_document_fixture::entry;
using served_document_fixture::layered;

namespace
{

const std::string described =
        "<robot name=\"r\" version=\"1.0\" xmlns:sim=\"urn:sim\" sim:kind=\"arm\">"
        "<material name=\"wood\"><color rgba=\"0.1 0.2 0.3 1\"/><texture filename=\"package://arm/materials/wood.png\"/></material>"
        "<sim:world gravity=\"9.8\"><sim:light tag=\"x\">warm</sim:light></sim:world>"
        "<link name=\"base\"><inertial><origin xyz=\"0 0 0.1\"/><mass value=\"2.5\"/><inertia ixx=\"1\" ixy=\"0\" ixz=\"0\" iyy=\"2\" iyz=\"0\" izz=\"3\"/></inertial>"
        "<visual><origin xyz=\"1 2 3\" rpy=\"0.1 0.2 0.3\"/><geometry><mesh filename=\"../meshes/base.stl\" scale=\"0.5 0.5 0.5\"/></geometry><material name=\"wood\"/></visual>"
        "<collision><geometry><cylinder radius=\"0.1\" length=\"0.4\"/></geometry></collision></link>" +
        link_of("palm", mesh("package://hand/meshes/base.stl")) +
        "<joint name=\"turn\" type=\"revolute\"><origin xyz=\"0.1 0 0.25\" rpy=\"0 0.5 0\"/><parent link=\"base\"/><child link=\"palm\"/><axis xyz=\"0 0 1\"/>"
        "<limit lower=\"-1\" upper=\"1.5\" effort=\"5\" velocity=\"2\"/><dynamics damping=\"0.7\"/></joint></robot>";

const std::vector<entry> packages{{"arm", "urdf/arm.urdf", described},
                                  {"arm", "materials/wood.png", "wood"},
                                  {"arm", "meshes/base.stl", std::string("solid\0base", 10)},
                                  {"hand", "meshes/base.stl", "solid palm"}};

attempt loaded(layered &stack, const meios::served_reference &document)
{
    attempt made = stack.load(document);
    if(!made.loaded)
        FAIL(made.loaded.error().message);
    CHECK(made.records.empty());
    return made;
}

std::filesystem::path bundled(const include_tree::tree &held, layered &stack, const attempt &made)
{
    const std::filesystem::path archive = held.root() / "bot.zip";
    meios::scanner_registry registry;
    meios::emit_result out{};
    bundle_to_zip(made.loaded->robot, stack.sources(), registry, {archive, "bot", {false}, 6, false}, out, stack.log());
    REQUIRE(out.status == meios::emit_status::ok);
    return archive;
}

// A bundle is another document with files of its own, so a location, a reference and a path differ by design.
void judge(const leaf &again, const leaf &first)
{
    INFO(first.at << ": '" << again.text << "' for '" << first.text << '\'');
    CHECK(again.at == first.at);
    CHECK(again.kind == first.kind);
    if(first.kind == leaf_kind::value || first.kind == leaf_kind::foreign)
        CHECK(again.text == first.text);
    if(first.kind == leaf_kind::reference)
        CHECK(again.text.starts_with("package://bot/"));
    if(first.kind == leaf_kind::file)
        CHECK(include_tree::read_file(again.text) == include_tree::read_file(first.text));
}

}

TEST_CASE("a bundle in a zip opens as one package and loads to the robot it was written from", "[io][zip][bundle]")
{
    const include_tree::tree held;
    layered directory;
    directory.directory(served_document_fixture::written(held, "ws", packages));
    const attempt first                 = loaded(directory, {"arm", "urdf/arm.urdf"});
    const std::filesystem::path archive = bundled(held, directory, first);

    layered zip;
    zip.source(meios::zip_source{meios::zip_input::file(archive), meios::zip_layout::one_package("bot"), zip.log()});
    const attempt again = loaded(zip, {"bot", "bot.urdf"});

    const record_leaves::leaves before = record_leaves::leaves_of(first.loaded->robot);
    const record_leaves::leaves after  = record_leaves::leaves_of(again.loaded->robot);
    REQUIRE(after.size() == before.size());
    for(std::size_t at = 0; at < before.size(); ++at)
        judge(after[at], before[at]);
    CHECK(served_document_fixture::mesh_bytes(again, "base") == std::string("solid\0base", 10));
    CHECK(served_document_fixture::mesh_bytes(again, "palm") == "solid palm");
}
