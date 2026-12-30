#include "sdf_load_fixture.h"
#include "load_served_document_fixture.h"

#include <meios/urdf.h>

#include <meios/io/served_reference.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <filesystem>

using meios::completeness;
using meios::missing_asset;
using meios::diagnostic_code;
using meios::served_reference;
using served_document_fixture::entry;
using served_document_fixture::layered;

namespace
{

const served_reference arm{"p", "sdf/arm.sdf"};
const std::string relative_mesh = "meshes/shell.stl";
const std::string bare_model    = in_model("<link name=\"base\"/>");

std::string showing(const std::string &uri)
{
    return in_link("<visual name=\"shell\"><geometry><mesh><uri>" + uri + "</uri></mesh></geometry></visual>");
}

template<typename Document>
load_outcome load_from(layered &layers, const Document &document, const meios::sdf_load_options &opts = {})
{
    return meios::load_sdf(document, opts, layers.sources(), layers.log());
}

std::string mesh_bytes(const load_outcome &loaded)
{
    return served_document_fixture::mesh_bytes({loaded, {}}, "base");
}

void check_same_refusal(const load_outcome &as_sdf, const load_outcome &as_urdf, diagnostic_code code)
{
    REQUIRE_FALSE(as_sdf.has_value());
    REQUIRE_FALSE(as_urdf.has_value());
    CHECK(as_sdf.error().code == code);
    CHECK(as_urdf.error().code == code);
    CHECK(meios::to_string(as_sdf.error().loc) == meios::to_string(as_urdf.error().loc));
    CHECK(as_sdf.error().message == as_urdf.error().message);
    CHECK(as_sdf.error().diagnostics.size() == as_urdf.error().diagnostics.size());
}

}

TEST_CASE("a served document has the relative mesh of the layer that served it", "[sdf][load_sdf][served]")
{
    const include_tree::tree held;
    held.write("above/p/sdf/" + relative_mesh, "above");
    held.write("below/p/sdf/" + relative_mesh, "below");
    held.write("below/p/sdf/arm.sdf", showing(relative_mesh));
    layered layers;
    layers.directory(held.root() / "above").memory({{"p", "sdf/arm.sdf", showing(relative_mesh)}, {"p", "sdf/" + relative_mesh, "serving"}}).directory(held.root() / "below");

    const load_outcome loaded = load_from(layers, arm);
    REQUIRE(loaded.has_value());
    CHECK(loaded->claims == meios::all_claims);
    CHECK(mesh_bytes(loaded) == "serving");

    layered directory;
    directory.directory(held.root() / "below");
    CHECK(mesh_bytes(load_from(directory, arm)) == "below");
}

TEST_CASE("a mesh that a served document names by its package is asked of the whole stack", "[sdf][load_sdf][served]")
{
    for(const std::string uri : {"model://q/a.stl", "package://q/a.stl"})
    {
        INFO(uri);
        layered layers;
        layers.memory({{"p", "sdf/arm.sdf", showing(uri)}}).memory({{"q", "a.stl", "other layer"}});
        const load_outcome loaded = load_from(layers, arm);
        CHECK(whole(loaded));
        CHECK(mesh_bytes(loaded) == "other layer");
    }
}

TEST_CASE("a relative mesh that leaves the package of a served document refuses the load, as in URDF", "[sdf][load_sdf][served][containment]")
{
    layered layers;
    layers.memory({{"p", "sdf/arm.sdf", showing("../../q/a.stl")}, {"p", "sdf/arm.urdf", served_document_fixture::writing("../../q/a.stl")}, {"q", "a.stl", "other package"}});
    const load_outcome as_sdf  = load_from(layers, arm);
    const load_outcome as_urdf = layers.load(served_reference{"p", "sdf/arm.urdf"}).loaded;
    REQUIRE_FALSE(as_sdf.has_value());
    REQUIRE_FALSE(as_urdf.has_value());
    CHECK(as_sdf.error().code == diagnostic_code::uncontained_asset);
    CHECK(as_urdf.error().code == diagnostic_code::uncontained_asset);
}

TEST_CASE("a served reference that names no document is refused as load_urdf refuses it", "[sdf][load_sdf][served]")
{
    const include_tree::tree held;
    held.write("R/p/folder.sdf/inner", "");
    layered layers;
    layers.memory({{"p", "a", bare_model}, {"q", "arm.sdf", bare_model}}).directory(held.root() / "R");

    struct refused_reference
    {
        served_reference asked;
        diagnostic_code code;
    };
    const std::vector<refused_reference> cases{{{"", "a"}, diagnostic_code::malformed_asset_uri},
                                               {{"p", ""}, diagnostic_code::malformed_asset_uri},
                                               {{"p", "/a"}, diagnostic_code::malformed_asset_uri},
                                               {{"..", "a"}, diagnostic_code::malformed_asset_uri},
                                               {{"p", "../q/arm.sdf"}, diagnostic_code::uncontained_asset},
                                               {{"p", "absent.sdf"}, diagnostic_code::cannot_open},
                                               {{"p", "folder.sdf"}, diagnostic_code::cannot_open}};
    for(const refused_reference &one : cases)
    {
        INFO(one.asked.package << " / " << one.asked.relative);
        check_same_refusal(load_from(layers, one.asked), layers.load(one.asked).loaded, one.code);
    }
}

TEST_CASE("a file loads by its path with the meshes of the caller's stack, which the package roots do not add to", "[sdf][load_sdf]")
{
    const include_tree::tree held;
    held.write("models/q/a.stl", "below a root");
    const std::filesystem::path file = written(held, showing("model://q/a.stl"));
    layered layers;
    layers.memory({{"q", "a.stl", "in a layer"}});
    const load_outcome loaded = load_from(layers, file);
    CHECK(whole(loaded));
    CHECK(mesh_bytes(loaded) == "in a layer");

    layered none;
    meios::sdf_load_options opts;
    opts.package_roots         = {held.root() / "models"};
    const load_outcome refused = load_from(none, file, opts);
    REQUIRE_FALSE(refused.has_value());
    CHECK(refused.error().code == diagnostic_code::unresolved_asset);
}

TEST_CASE("a load after a refused one, through one stack and one log, has its own records alone", "[sdf][load_sdf][served]")
{
    layered layers;
    layers.memory({{"p", "broken.sdf", "<sdf"}, {"p", "bare.sdf", bare_model}, {"p", "sdf/arm.sdf", showing(relative_mesh)}});
    meios::sdf_load_options opts;
    opts.on_missing            = missing_asset::warn;
    const load_outcome refused = load_from(layers, served_reference{"p", "broken.sdf"}, opts);
    REQUIRE_FALSE(refused.has_value());
    CHECK(refused.error().code == diagnostic_code::xml_parse_error);

    const load_outcome warned = load_from(layers, arm, opts);
    REQUIRE(warned.has_value());
    REQUIRE(warned->diagnostics.size() == 1);
    CHECK(warned->diagnostics.front().code == diagnostic_code::unresolved_asset);
    CHECK(warned->claims == (meios::all_claims & ~completeness::deployment_complete));
    CHECK(whole(load_from(layers, served_reference{"p", "bare.sdf"}, opts)));
}

TEST_CASE("a sink gets the records of a load through the caller's stack, and no call of a refused one", "[sdf][load_sdf][served]")
{
    const include_tree::tree held;
    layered layers;
    layers.memory({{"p", "sdf/arm.sdf", showing("model://q/a.stl")}, {"q", "a.stl", "solid"}});
    noting_sink by_path;
    noting_sink by_reference;
    noting_sink refused;
    const meios::sdf_load_options opts;
    const meios::load_summary named  = meios::load_sdf_into(written(held, showing("model://q/a.stl")), opts, layers.sources(), by_path, layers.log());
    const meios::load_summary served = meios::load_sdf_into(arm, opts, layers.sources(), by_reference, layers.log());
    CHECK(named.claims == meios::all_claims);
    CHECK(served.claims == meios::all_claims);
    REQUIRE_FALSE(by_path.calls.empty());
    CHECK(by_path.calls.back() == "finish");
    CHECK(by_path.calls == by_reference.calls);

    CHECK_FALSE(meios::load_sdf_into(served_reference{"p", "absent.sdf"}, opts, layers.sources(), refused, layers.log()).diagnostics.empty());
    CHECK(refused.calls.empty());
}
