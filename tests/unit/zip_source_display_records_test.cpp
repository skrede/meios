#include "record_locations.h"
#include "zip_source_sweep.h"
#include "xacro_include_tree.h"
#include "zip_source_fixture.h"
#include "load_asset_places_fixture.h"
#include "load_served_document_fixture.h"

#include <meios/urdf.h>
#include <meios/bundle.h>

#ifdef MEIOS_TEST_ARCHIVE_ZIP
    #include <meios/archive/zip_writer.h>
#endif

#include <meios/io/served_reference.h>

#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/diagnostic_code.h>

#include <catch2/catch_test_macros.hpp>

#include <set>
#include <string>
#include <vector>
#include <variant>
#include <algorithm>
#include <filesystem>

using zip_source_fixture::entry;
using asset_places_fixture::noted;
using asset_places_fixture::attempt;
using served_document_fixture::layered;

namespace
{

const meios::served_reference document{"arm", "urdf/arm.urdf"};

const std::string described = "<robot name=\"r\" xmlns:sim=\"urn:sim\" sim:kind=\"arm\">\n"
                              "<material name=\"wood\"><texture filename=\"package://arm/materials/wood.png\"/></material>\n"
                              "<sim:world gravity=\"9.8\"><sim:light tag=\"x\"><sim:color tag=\"y\"/></sim:light></sim:world>\n"
                              "<link name=\"a\" sim:tag=\"z\"><visual><geometry><mesh filename=\"package://arm/meshes/part.obj\"/></geometry>"
                              "<material name=\"wood\"/></visual></link>\n"
                              "<link name=\"b\"/>\n"
                              "<joint name=\"j\" type=\"fixed\"><parent link=\"a\"/><child link=\"b\"/><sim:motor gear=\"3\"/></joint></robot>";

const std::vector<entry> archive{{"arm/urdf/arm.urdf", described}, {"arm/meshes/part.obj", "mtllib part.mtl\n"}, {"arm/materials/wood.png", "wood"}, {"torn/part.mtl", "part"}};

meios::urdf_load_options lenient()
{
    meios::urdf_load_options opts;
    opts.strict = meios::strictness::warn;
    return opts;
}

struct zipped
{
    explicit zipped(const std::string &bytes)
            : held()
            , stack()
            , shown((held.root() / "robot.zip").generic_string() + "!/")
    {
        stack.source(zip_source_fixture::opened_at(held.write("robot.zip", bytes), stack.log()));
    }

    include_tree::tree held;
    layered stack;
    std::string shown;
};

bool is_unpacked_file(zipped &zip, const std::string &path)
{
    const std::filesystem::path root = statement_of(zip.stack.sources().layers().front()).directories.at(0);
    return asset_places_fixture::slashed(path).starts_with(root.generic_string() + '/') && std::filesystem::is_regular_file(path);
}

// Answers one child for every mesh, in the way a scanner names a material file.
struct naming_scanner
{
    std::string child;

    std::vector<std::string> scan(const meios::resolved_asset &, meios::log_sink &) const
    {
        return {child};
    }
};

meios::scanner_registry naming(const std::string &child)
{
    meios::scanner_registry registry;
    registry.register_scanner("obj", meios::scanner_handle(naming_scanner{child}));
    return registry;
}

using bundling = void (*)(zipped &, const meios::model<> &, meios::scanner_registry &, meios::log_sink &);

void to_folder(zipped &zip, const meios::model<> &robot, meios::scanner_registry &registry, meios::log_sink &log)
{
    meios::emit_result out{};
    bundle_to_folder(robot, zip.stack.sources(), registry, {zip.held.root() / "out", "bot", {false}, false}, out, log);
}

#ifdef MEIOS_TEST_ARCHIVE_ZIP
void to_zip(zipped &zip, const meios::model<> &robot, meios::scanner_registry &registry, meios::log_sink &log)
{
    meios::emit_result out{};
    bundle_to_zip(robot, zip.stack.sources(), registry, {zip.held.root() / "out.zip", "bot", {false}, 6, false}, out, log);
}

const std::vector<bundling> writers{to_folder, to_zip};
#else
const std::vector<bundling> writers{to_folder};
#endif

std::vector<noted> bundled(zipped &zip, const attempt &made, bundling write, const std::string &child)
{
    REQUIRE(made.loaded.has_value());
    std::vector<noted> records;
    meios::log_sink_f log{asset_places_fixture::recorder{records}};
    meios::scanner_registry registry = naming(child);
    write(zip, made.loaded->robot, registry, log);
    zip_source_sweep::clean("heard", records);
    return records;
}

}

TEST_CASE("every location of a model from a zip names the entry, and its assets are files to open", "[io][zip][display]")
{
    zipped zip(zip_source_fixture::archived(archive));
    const attempt made = zip.stack.load(document, lenient());
    REQUIRE(made.loaded.has_value());
    zip_source_sweep::clean(made);
    std::set<std::string> found;
    for(const record_locations::named_location &each : record_locations::located(made.loaded->robot))
    {
        found.insert(each.member);
        CHECK(each.at.file.generic_string() == zip.shown + "arm/urdf/arm.urdf");
        CHECK(each.at.line > 0);
    }
    CHECK(found ==
          std::set<std::string>{"link origin_loc", "joint origin_loc", "extension", "extension attribute", "extension child", "extension child attribute", "extension child child",
                                "extension child child attribute"});
    const auto &shape = made.loaded->robot.links.front().visuals.front().geom.shape;
    CHECK(is_unpacked_file(zip, std::get<meios::mesh<>>(shape).resolved_path.value()));
    CHECK(is_unpacked_file(zip, made.loaded->robot.materials.front().resolved_texture.value()));
}

TEST_CASE("a bundle written from a zip's model reports a child its layer refused at the entry of the mesh", "[io][zip][display]")
{
    for(const bundling write : writers)
    {
        zipped zip(zip_source_fixture::flipped(zip_source_fixture::archived(archive), "torn/part.mtl"));
        const attempt made = zip.stack.load(document, lenient());
        const auto at_mesh = [&zip](const noted &one) { return one.loc.file.generic_string() == zip.shown + "arm/meshes/part.obj"; };
        CHECK(std::ranges::count_if(bundled(zip, made, write, "package://torn/part.mtl"), at_mesh) == 1);
        CHECK(bundled(zip, made, write, "package://arm/meshes/none.mtl").size() == 1);
    }
}

TEST_CASE("a bundle that cannot copy a mesh of a zip's model names the entry", "[io][zip][display]")
{
    for(const bundling write : writers)
    {
        zipped zip(zip_source_fixture::archived(archive));
        const attempt made = zip.stack.load(document, lenient());
        std::filesystem::remove(zip.stack.sources().layers().front().path_of("arm", "meshes/part.obj").value());
        const auto names_mesh = [&zip](const noted &one) { return one.message.find('\'' + zip.shown + "arm/meshes/part.obj'") != std::string::npos; };
        CHECK(std::ranges::count_if(bundled(zip, made, write, "package://torn/part.mtl"), names_mesh) == 1);
    }
}
