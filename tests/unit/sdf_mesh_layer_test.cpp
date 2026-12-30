#include "sdf_mesh_fixture.h"
#include "unpacked_layer_fixture.h"
#include "load_beside_root_fixture.h"
#include "load_refused_layer_fixture.h"

#include <meios/io/bundle_source.h>
#include <meios/io/directory_source.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <optional>

using unpacked_layer_fixture::shelf;

namespace
{

const std::string rest = "robot/meshes/arm.stl";

// The document lies where no relative lookup finds the file.
sdf_setup reading_from(const include_tree::tree &held, meios::source_stack &sources)
{
    sdf_setup setup;
    setup.document = held.root() / "doc" / "arm.sdf";
    setup.sources  = sources;
    return setup;
}

void check_both_schemes(const include_tree::tree &held, meios::source_stack &sources, const std::filesystem::path &expected)
{
    for(const std::string &uri : {"model://" + rest, "package://" + rest})
    {
        CAPTURE(uri);
        const sdf_reading out = read_sdf(by_uri(uri), reading_from(held, sources));
        CHECK(out.records.empty());
        CHECK(out.claims == meios::all_claims);
        CHECK(resolves_to(out, expected));
        REQUIRE(only_mesh(out));
        CHECK(only_mesh(out)->filename == uri);
        CHECK(only_mesh(out)->resolved_path == only_mesh(read_urdf_mesh(uri, reading_from(held, sources)))->resolved_path);
    }
}

meios::source_stack unpacked(const include_tree::tree &held)
{
    return meios::source_stack{unpacked_layer_fixture::layer(held, {{rest, solid, shelf::listed}, {"robot/arm.sdf", "", shelf::listed}})};
}

}

TEST_CASE("a directory of packages serves a mesh under both schemes", "[sdf][mesh][layer]")
{
    const include_tree::tree held;
    const std::filesystem::path file = held.write("models/" + rest, solid);
    meios::log_sink silent;
    meios::source_stack directory{meios::directory_source{held.root() / "models", silent}};
    check_both_schemes(held, directory, file);
    meios::source_stack bundle{meios::bundle_source{held.root() / "models", silent}};
    check_both_schemes(held, bundle, file);
}

TEST_CASE("an unpacked archive serves a mesh under both schemes", "[sdf][mesh][layer][unpacked]")
{
    const include_tree::tree held;
    meios::source_stack sources = unpacked(held);
    check_both_schemes(held, sources, unpacked_layer_fixture::unpacked_root(held) / rest);
}

TEST_CASE("the file is the one a URDF load finds below the same package root", "[sdf][mesh][layer]")
{
    const include_tree::tree held;
    const std::filesystem::path file = held.write("root/" + rest, solid);
    CHECK(beside_root_fixture::resolves_to(meios::load_urdf(beside_root_fixture::mesh_document(held, "model://" + rest), beside_root_fixture::rooted(held)), file));
    meios::log_sink silent;
    meios::source_stack sources{meios::directory_source{held.root() / "root", silent}};
    CHECK(resolves_to(read_sdf(by_uri("model://" + rest), reading_from(held, sources)), file));
}

TEST_CASE("a package root of the context admits a path below it and is no layer, in both readers", "[sdf][mesh][layer]")
{
    const include_tree::tree held;
    const std::filesystem::path file = held.write("root/" + rest, solid);
    meios::source_stack none;
    sdf_setup setup = reading_from(held, none);
    CHECK(coded(read_sdf(by_uri(file.generic_string()), setup), meios::diagnostic_code::uncontained_asset) == 1);

    setup.package_roots = {held.root() / "root"};
    CHECK(resolves_to(read_sdf(by_uri(file.generic_string()), setup), file));
    CHECK(coded(read_sdf(by_uri("model://" + rest), setup), meios::diagnostic_code::unresolved_asset) == 1);
    CHECK(coded(read_urdf_mesh("model://" + rest, setup), meios::diagnostic_code::unresolved_asset) == 1);
}

TEST_CASE("a mesh next to a document in an unpacked archive is found there", "[sdf][mesh][layer][unpacked]")
{
    const include_tree::tree held;
    meios::source_stack sources = unpacked(held);
    sdf_setup setup             = reading_from(held, sources);
    setup.document              = unpacked_layer_fixture::unpacked_root(held) / "robot" / "arm.sdf";
    CHECK(resolves_to(read_sdf(by_uri("meshes/arm.stl"), setup), unpacked_layer_fixture::unpacked_root(held) / rest));
}

TEST_CASE("a lookup that fails refuses the reference at every setting for a missing file, and the model arrives", "[sdf][mesh][layer]")
{
    meios::log_sink silent;
    const include_tree::tree held;
    for(const meios::operation_kind operation : {meios::operation_kind::status, meios::operation_kind::unpack})
        for(const meios::missing_asset on_missing : {meios::missing_asset::fail, meios::missing_asset::warn, meios::missing_asset::skip})
        {
            meios::source_stack sources{refused_layer_fixture::failing_layer{operation, true, silent}};
            sdf_setup setup       = reading_from(held, sources);
            setup.on_missing      = on_missing;
            const sdf_reading out = read_sdf(by_uri("model://pkg/arm.stl"), setup);
            CHECK(out.errors == 1);
            CHECK(coded(out, meios::diagnostic_code::unresolved_asset, "the crate is torn") == 1);
            REQUIRE(only_mesh(out));
            CHECK_FALSE(only_mesh(out)->resolved_path);
        }
}

TEST_CASE("no layer is asked for a mesh of which only a part is meant", "[sdf][mesh][layer][unpacked]")
{
    const include_tree::tree held;
    meios::source_stack sources          = unpacked(held);
    const std::filesystem::path unpacked = unpacked_layer_fixture::unpacked_root(held) / rest;
    const std::string uri                = "<uri>model://" + rest + "</uri>";

    CHECK(read_sdf(meshed(uri + "<submesh><name>lid</name></submesh>"), reading_from(held, sources)).records.size() == 1);
    CHECK_FALSE(std::filesystem::exists(unpacked));
    CHECK(resolves_to(read_sdf(meshed(uri), reading_from(held, sources)), unpacked));
    CHECK(std::filesystem::exists(unpacked));
}
