#include "zip_source_sweep.h"
#include "xacro_include_tree.h"
#include "zip_source_fixture.h"
#include "flatten_rebased_fixture.h"
#include "load_asset_places_fixture.h"
#include "zip_source_flatten_fixture.h"
#include "load_served_document_fixture.h"

#include <meios/urdf.h>
#include <meios/bundle.h>

#include <meios/io/served_reference.h>

#include <meios/diagnostic/missing_asset.h>
#include <meios/diagnostic/diagnostic_code.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <sstream>

using zip_flatten_fixture::holds;
using zip_flatten_fixture::written;
using zip_flatten_fixture::packages;
using zip_source_fixture::entry;
using asset_places_fixture::attempt;
using flatten_rebased_fixture::texts;
using flatten_rebased_fixture::contents;
using served_document_fixture::layered;

namespace
{

const std::string document =
        include_tree::robot("<material name=\"wood\"><texture filename=\"../materials/wood.png\"/></material><link name=\"a\">"
                            "<visual><geometry><mesh filename=\"../meshes/x.stl\"/></geometry><material name=\"\"><texture filename=\"../materials/rust.png\"/></material></visual>"
                            "<collision><geometry><mesh filename=\"../meshes/hull.stl\"/></geometry></collision></link>");

const std::vector<entry> archive{
        {"arm/urdf/arm.xacro", document}, {"arm/meshes/x.stl", "x mesh"}, {"arm/meshes/hull.stl", "hull"}, {"arm/materials/wood.png", "wood"}, {"arm/materials/rust.png", "rust"}};

const std::string missing = include_tree::robot("<link name=\"a\"><visual><geometry><mesh filename=\"../meshes/none.stl\"/></geometry></visual></link>");

std::string joined_by(const std::string &name)
{
    return include_tree::robot("<link name=\"a\"/><link name=\"b\"/><joint name=\"" + name + "\" type=\"fixed\"><parent link=\"a\"/><child link=\"b\"/></joint>");
}

}

TEST_CASE("a relative reference of a document in a zip is written by package where the sources are given", "[io][zip][flatten]")
{
    packages zip(archive, true);
    const attempt made = zip.stack.load(meios::served_reference{"arm", "urdf/arm.xacro"});
    REQUIRE(made.loaded.has_value());
    CHECK(texts(made) == std::vector<std::string>{"../meshes/x.stl", "../materials/wood.png"});

    const written out = zip_flatten_fixture::flattened(made.loaded->robot, zip.stack.sources());
    CHECK(out.status == meios::emit_status::ok);
    CHECK(out.records.empty());
    zip_source_sweep::clean("written", out.text);
    CHECK(holds(out.text, "\"package://arm/meshes/hull.stl\""));
    CHECK(holds(out.text, "\"package://arm/materials/rust.png\""));

    const attempt again = zip.stack.load(zip.held.write("elsewhere/saved/flat.urdf", out.text));
    CHECK(texts(again) == std::vector<std::string>{"package://arm/meshes/x.stl", "package://arm/materials/wood.png"});
    CHECK(contents(again) == contents(made));
    CHECK(contents(again) == std::vector<std::string>{"x mesh", "wood"});
    CHECK(zip_flatten_fixture::flattened_alone(again.loaded->robot).text == out.text);
}

TEST_CASE("a relative reference of a document in a zip is refused where no sources are given", "[io][zip][flatten]")
{
    packages zip(archive, true);
    zip_flatten_fixture::refused(zip_flatten_fixture::flattened_alone(zip.load().robot), "'../materials/wood.png'");

    const auto parsed = [&zip](written &out, meios::log_sink &log)
    {
        std::ostringstream text;
        meios::core_evaluator eval;
        meios::urdf_writer writer(text, log);
        meios::parse_context context{zip.stack.sources(),
                                     eval,
                                     log,
                                     meios::missing_asset::warn,
                                     meios::topology_policy::warn,
                                     meios::material_policy::warn,
                                     meios::strictness::warn,
                                     zip.stack.sources().layers().front().path_of("arm", "urdf/arm.xacro").value()};
        meios::basic_parser<meios::urdf_reader>(context).parse(document, writer);
        out.status = writer.status().status;
        out.text   = text.str();
    };
    zip_flatten_fixture::refused(zip_flatten_fixture::heard(parsed), "'../materials/wood.png'");
}

TEST_CASE("a relative reference is written unchanged where the document came from a directory", "[io][zip][flatten]")
{
    packages plain(archive, false);
    const meios::model<> robot = plain.load().robot;
    const written alone        = zip_flatten_fixture::flattened_alone(robot);
    CHECK(alone.status == meios::emit_status::ok);
    CHECK(holds(alone.text, "\"../meshes/x.stl\""));
    CHECK(zip_flatten_fixture::flattened(robot, plain.stack.sources()).text == alone.text);
}

TEST_CASE("a relative reference of a document in a zip is bundled, and one left unresolved refuses nothing", "[io][zip][flatten]")
{
    packages zip(archive, true);
    for(const written &out : zip_flatten_fixture::bundled(zip.load().robot, zip))
    {
        CHECK(out.status == meios::emit_status::ok);
        CHECK(holds(out.text, "\"package://bot/meshes/"));
        zip_source_sweep::clean("written", out.text);
    }

    packages gap({{"arm/urdf/arm.xacro", missing}}, true);
    meios::urdf_load_options tolerant;
    tolerant.on_missing        = meios::missing_asset::warn;
    const meios::model<> robot = gap.load(tolerant).robot;
    for(const written &out : {zip_flatten_fixture::flattened_alone(robot), zip_flatten_fixture::flattened(robot, gap.stack.sources())})
    {
        CHECK(out.status == meios::emit_status::ok);
        CHECK(holds(out.text, "\"../meshes/none.stl\""));
    }
}

TEST_CASE("a name holding a path of a zip's package is refused with the sources too", "[io][zip][flatten]")
{
    packages zip({{"arm/urdf/arm.xacro", joined_by("$(find arm)/j")}}, true);
    const meios::model<> robot = zip.load().robot;
    zip_flatten_fixture::refused(zip_flatten_fixture::flattened_alone(robot), "'name' of <joint>");
    zip_flatten_fixture::refused(zip_flatten_fixture::flattened(robot, zip.stack.sources()), "'name' of <joint>");
}

TEST_CASE("a warning says where another source answers a package reference written for a relative one", "[io][zip][flatten]")
{
    const include_tree::tree held;
    layered stack;
    stack.memory({{"arm", "meshes/x.stl", "above"}}).source(zip_source_fixture::opened(held, archive, stack.log()));
    const attempt made = stack.load(meios::served_reference{"arm", "urdf/arm.xacro"});
    REQUIRE(made.loaded.has_value());

    const written out = zip_flatten_fixture::flattened(made.loaded->robot, stack.sources());
    CHECK(out.status == meios::emit_status::ok);
    REQUIRE(out.records.size() == 1);
    CHECK(out.records.front().code == meios::diagnostic_code::ambiguous_asset_base);
    CHECK(out.records.front().loc.line == 1);
    CHECK(holds(out.records.front().message, "'package://arm/meshes/x.stl'"));
}

TEST_CASE("a relative reference of a document served as bytes is written unchanged, whatever its package is called", "[io][zip][flatten]")
{
    for(const std::string package : {"arm", "zip"})
    {
        layered stack;
        stack.memory({{package, "urdf/arm.xacro", document},
                      {package, "meshes/x.stl", "x"},
                      {package, "meshes/hull.stl", "h"},
                      {package, "materials/wood.png", "w"},
                      {package, "materials/rust.png", "r"}});
        const attempt made = stack.load(meios::served_reference{package, "urdf/arm.xacro"});
        REQUIRE(made.loaded.has_value());
        const written out = zip_flatten_fixture::flattened_alone(made.loaded->robot);
        CHECK(out.status == meios::emit_status::ok);
        CHECK(holds(out.text, "\"../meshes/x.stl\""));
    }
}
