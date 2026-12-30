#include "record_locations.h"
#include "zip_source_sweep.h"
#include "xacro_include_tree.h"
#include "zip_source_fixture.h"
#include "flatten_rebased_fixture.h"
#include "load_asset_places_fixture.h"
#include "load_served_document_fixture.h"

#include <meios/urdf.h>
#include <meios/bundle.h>

#include <meios/io/served_reference.h>

#include <meios/diagnostic/level.h>
#include <meios/diagnostic/missing_asset.h>
#include <meios/diagnostic/diagnostic_code.h>
#include <meios/diagnostic/topology_policy.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <variant>
#include <filesystem>

using include_tree::robot;
using zip_source_fixture::entry;
using asset_origin_fixture::mesh;
using asset_origin_fixture::link_of;
using asset_origin_fixture::joined_to;
using asset_places_fixture::attempt;
using flatten_rebased_fixture::texts;
using flatten_rebased_fixture::contents;
using flatten_rebased_fixture::flattened;
using flatten_rebased_fixture::references;
using served_document_fixture::layered;

namespace
{

// The files of the package named by it, by a find, through another package and by an included file beside them.
const std::string named = robot("<material name=\"wood\"><texture filename=\"file://$(find arm)/materials/wood.png\"/></material>" +
                                link_of("base", mesh("package://arm/meshes/base.stl")) + link_of("tool", mesh("$(find arm)/meshes/tool.stl")) +
                                link_of("palm", mesh("$(find arm)/../hand/meshes/palm.stl")) + joined_to("base", "tool") + joined_to("base", "palm"));

const std::vector<entry> archive{{"arm/urdf/arm.xacro", named},
                                 {"arm/meshes/base.stl", "base mesh"},
                                 {"arm/meshes/tool.stl", "tool mesh"},
                                 {"arm/materials/wood.png", "wood"},
                                 {"hand/meshes/palm.stl", "palm mesh"}};

const std::vector<std::string> carried{"package://arm/meshes/base.stl", "package://arm/meshes/tool.stl", "package://hand/meshes/palm.stl", "package://arm/materials/wood.png"};

struct zipped
{
    explicit zipped(const std::vector<entry> &entries = archive)
            : held()
            , stack()
    {
        stack.source(zip_source_fixture::opened(held, entries, stack.log()));
    }

    include_tree::tree held;
    layered stack;
};

// The text is saved where neither the description nor the archive lies.
void reloads(zipped &zip, const attempt &made)
{
    REQUIRE(made.loaded.has_value());
    CHECK(made.records.empty());
    CHECK(texts(made) == carried);
    const std::string text = flattened(made);
    zip_source_sweep::clean("flattened", text);

    const attempt again = zip.stack.load(zip.held.write("elsewhere/saved/flat.urdf", text));
    REQUIRE(again.loaded.has_value());
    CHECK(again.records.empty());
    CHECK(contents(again) == contents(made));
    CHECK(contents(again) == std::vector<std::string>{"base mesh", "tool mesh", "palm mesh", "wood"});
    CHECK(flattened(again) == text);
}

}

TEST_CASE("a description on disk using packages of a zip is flattened without a scratch path and loads again with the zip", "[io][zip][flatten]")
{
    zipped zip;
    reloads(zip, zip.stack.load(zip.held.write("doc/arm.xacro", named)));
}

TEST_CASE("a description inside a zip naming its files by package is flattened without a scratch path and loads again with the zip", "[io][zip][flatten]")
{
    zipped zip;
    reloads(zip, zip.stack.load(meios::served_reference{"arm", "urdf/arm.xacro"}));
}

TEST_CASE("a mesh a zip does not hold by the steps written is carried by its package and is missing again on reload", "[io][zip][flatten]")
{
    zipped zip;
    meios::urdf_load_options tolerant;
    tolerant.on_missing = meios::missing_asset::warn;
    for(const std::string rest : {"arm/meshes/none.stl", "arm/none/../meshes/base.stl", "hand/."})
    {
        INFO(rest);
        const attempt made  = zip.stack.load(zip.held.write("doc/arm.xacro", robot(link_of("a", mesh("$(find arm)/../" + rest)))), tolerant);
        const attempt again = zip.stack.load(zip.held.write("elsewhere/flat.urdf", flattened(made)), tolerant);
        CHECK(texts(made) == std::vector<std::string>{"package://" + rest});
        CHECK(references(again) == references(made));
        CHECK(asset_places_fixture::only(again, meios::level::warn, meios::diagnostic_code::unresolved_asset));
    }
}

TEST_CASE("a mesh that is an unsmudged pointer is carried by its package by a parser that goes on", "[io][zip][flatten]")
{
    zipped zip({{"arm/meshes/base.stl", "version https://git-lfs.github.com/spec/v1\noid sha256:0\nsize 1\n"}});
    const std::filesystem::path file = zip.stack.sources().layers().front().path_of("arm", "meshes/base.stl").value();
    meios::core_evaluator eval;
    meios::parse_context context{
            zip.stack.sources(),       eval, zip.stack.log(), meios::missing_asset::warn, meios::topology_policy::warn, meios::material_policy::warn, meios::strictness::warn,
            zip.held.root() / "a.urdf"};
    record_locations::gathering_sink sink;
    meios::basic_parser<meios::urdf_reader>(context).parse(robot(link_of("a", mesh(file.generic_string()))), sink);
    REQUIRE(sink.kept.links.size() == 1);
    const auto &shape = std::get<meios::mesh<>>(sink.kept.links.front().visuals.front().geom.shape);
    CHECK(shape.filename == "package://arm/meshes/base.stl");
    CHECK_FALSE(shape.resolved_path.has_value());
}
