#include "sdf_mesh_fixture.h"

#include <meios/io/directory_source.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <optional>

using meios::diagnostic_code;

namespace
{

// Every mesh here is written next to the document or in the package `robot` of the one layer.
class mesh_place
{
public:
    mesh_place()
            : m_silent()
            , m_held()
            , m_sources{meios::directory_source{m_held.root() / "models", m_silent}}
    {
        m_held.write("models/robot/meshes/arm.stl", solid);
        m_held.write("doc/meshes/arm.stl", solid);
    }

    const include_tree::tree &held() const
    {
        return m_held;
    }

    sdf_setup setup(meios::missing_asset on_missing = meios::missing_asset::warn)
    {
        sdf_setup out;
        out.document   = m_held.root() / "doc" / "arm.sdf";
        out.sources    = m_sources;
        out.on_missing = on_missing;
        return out;
    }

private:
    meios::log_sink m_silent;
    include_tree::tree m_held;
    meios::source_stack m_sources;
};

std::string scale_of(const sdf_reading &out)
{
    const std::optional<meios::mesh<double>> shape = only_mesh(out);
    return shape ? std::to_string(shape->scale.x) + ' ' + std::to_string(shape->scale.y) + ' ' + std::to_string(shape->scale.z) : "none";
}

void check_alike(mesh_place &place, const std::string &uri, diagnostic_code code)
{
    CAPTURE(uri);
    const sdf_reading sdf  = read_sdf(by_uri(uri), place.setup());
    const sdf_reading urdf = read_urdf_mesh(uri, place.setup());
    for(const sdf_reading &out : {sdf, urdf})
    {
        REQUIRE(out.records.size() == 1);
        CHECK(coded(out, code, uri) == 1);
        REQUIRE(only_mesh(out));
        CHECK_FALSE(only_mesh(out)->resolved_path);
        CHECK(only_mesh(out)->filename == uri);
    }
    CHECK(sdf.records.front().message == urdf.records.front().message);
    CHECK(sdf.records.front().loc.line == 2);
    CHECK(sdf.errors == urdf.errors);
    CHECK(sdf.claims == urdf.claims);
}

}

TEST_CASE("a mesh next to the document and an absolute one are found as in URDF", "[sdf][mesh]")
{
    mesh_place place;
    const std::filesystem::path beside = place.held().root() / "doc/meshes/arm.stl";
    for(const std::string &uri : {std::string("meshes/arm.stl"), beside.generic_string()})
    {
        CAPTURE(uri);
        const sdf_reading out = read_sdf(by_uri(uri), place.setup());
        CHECK(out.records.empty());
        CHECK(resolves_to(out, beside));
        REQUIRE(only_mesh(out));
        CHECK(only_mesh(out)->filename == uri);
        CHECK(only_mesh(out)->resolved_path == only_mesh(read_urdf_mesh(uri, place.setup()))->resolved_path);
    }
}

TEST_CASE("blank around a reference and the way its text is quoted change nothing", "[sdf][mesh]")
{
    mesh_place place;
    for(const char *uri : {" \n model://robot/meshes/arm.stl\t", "<![CDATA[model://robot/meshes/arm.stl]]>"})
    {
        const sdf_reading out = read_sdf(by_uri(uri), place.setup());
        CHECK(out.records.empty());
        CHECK(resolves_to(out, place.held().root() / "models/robot/meshes/arm.stl"));
        REQUIRE(only_mesh(out));
        CHECK(only_mesh(out)->filename == "model://robot/meshes/arm.stl");
    }
}

TEST_CASE("a scale arrives as written, and one that is absent or blank is one", "[sdf][mesh]")
{
    mesh_place place;
    const std::string uri = "<uri>meshes/arm.stl</uri>";
    CHECK(scale_of(read_sdf(meshed(uri + "<scale>2 0.5 -1</scale>"), place.setup())) == "2.000000 0.500000 -1.000000");
    for(const char *scale : {"", "<scale/>", "<scale> </scale>"})
        CHECK(scale_of(read_sdf(meshed(uri + scale), place.setup())) == "1.000000 1.000000 1.000000");

    const sdf_reading short_one = read_sdf(meshed(uri + "<scale>2</scale>"), place.setup());
    CHECK(short_one.records.size() == 1);
    CHECK(coded(short_one, diagnostic_code::vector_arity, "scale") == 1);
    CHECK(short_one.sink.calls.empty());
}

TEST_CASE("a mesh without a reference refuses at every setting, and so does a split one", "[sdf][mesh]")
{
    for(const meios::strictness strict : {meios::strictness::fail, meios::strictness::warn, meios::strictness::skip})
    {
        sdf_setup setup;
        setup.strict = strict;
        for(const char *body : {"", "<uri/>", "<uri> </uri>", "<uri><sim:a/></uri>"})
        {
            CAPTURE(body);
            const sdf_reading out = read_sdf(meshed(body), setup);
            CHECK(out.records.size() == 1);
            CHECK(coded(out, diagnostic_code::missing_required_field, "<mesh> declares no <uri>") == 1);
            CHECK(out.sink.calls.empty());
        }
        const sdf_reading split = read_sdf(by_uri("meshes/<sim:a/>arm.stl"), setup);
        CHECK(split.records.size() == 1);
        CHECK(coded(split, diagnostic_code::malformed_asset_uri, "<uri>") == 1);
        CHECK(split.sink.calls.empty());
    }
    CHECK(read_sdf(meshed("<scale>x</scale>")).errors == 2);
}

TEST_CASE("a file that is not there is graded by the setting for it, and the visual arrives", "[sdf][mesh]")
{
    mesh_place place;
    for(const meios::missing_asset on_missing : {meios::missing_asset::fail, meios::missing_asset::warn, meios::missing_asset::skip})
        for(const char *uri : {"model://robot/meshes/leg.stl", "model://absent/leg.stl", "meshes/leg.stl"})
        {
            CAPTURE(uri);
            const sdf_reading out  = read_sdf(by_uri(uri), place.setup(on_missing));
            const sdf_reading urdf = read_urdf_mesh(uri, place.setup(on_missing));
            CHECK(out.errors == (on_missing == meios::missing_asset::fail ? 1 : 0));
            CHECK(out.records.size() == (on_missing == meios::missing_asset::skip ? 0 : 1));
            CHECK(coded(out, diagnostic_code::unresolved_asset, uri) == out.records.size());
            CHECK_FALSE(meios::has(out.claims, meios::completeness::deployment_complete));
            CHECK(parsed_whole(out));
            CHECK(out.claims == urdf.claims);
            REQUIRE(only_mesh(out));
            CHECK_FALSE(only_mesh(out)->resolved_path);
        }
}

TEST_CASE("both readers refuse a reference with one code and one message", "[sdf][mesh]")
{
    mesh_place place;
    check_alike(place, "http://x/y.stl", diagnostic_code::unsupported_uri_scheme);
    check_alike(place, "MODEL://robot/meshes/arm.stl", diagnostic_code::unsupported_uri_scheme);
    check_alike(place, "file://host/x.stl", diagnostic_code::unsupported_uri_authority);
    for(const char *uri : {"model://../x.stl", "model://robot", "package://./x.stl"})
        check_alike(place, uri, diagnostic_code::malformed_asset_uri);

    const std::filesystem::path outside = place.held().write("outside/x.stl", solid);
    check_alike(place, outside.generic_string(), diagnostic_code::uncontained_asset);
    check_alike(place, "../outside/x.stl", diagnostic_code::uncontained_asset);
    if(include_tree::linked(outside, place.held().root() / "models/robot/linked.stl"))
        check_alike(place, "model://robot/linked.stl", diagnostic_code::uncontained_asset);

    place.held().write("models/robot/pointer.stl", "version https://git-lfs.github.com/spec/v1\noid sha256:4d7a2146\nsize 12345\n");
    check_alike(place, "model://robot/pointer.stl", diagnostic_code::lfs_pointer_asset);
}

TEST_CASE("the decomposition of a mesh is delivered beside the mesh that is read", "[sdf][mesh]")
{
    mesh_place place;
    const std::string body = "<uri>model://robot/meshes/arm.stl</uri><convex_decomposition><max_convex_hulls>4</max_convex_hulls></convex_decomposition>";
    const sdf_reading out  = read_sdf(meshed(body), place.setup());
    CHECK(out.records.size() == 1);
    CHECK(coded(out, diagnostic_code::unsupported_element, "<convex_decomposition>") == 1);
    CHECK(placed(out) == std::vector<std::string>{"convex_decomposition @ visual:base:0:geometry/mesh"});
    CHECK(resolves_to(out, place.held().root() / "models/robot/meshes/arm.stl"));
}
