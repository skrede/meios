#include "xacro_include_tree.h"
#include "flatten_rebased_fixture.h"
#include "load_asset_origin_fixture.h"
#include "load_asset_places_fixture.h"
#include "load_served_document_fixture.h"

#include <meios/urdf.h>

#include <meios/io/served_reference.h>

#include <meios/diagnostic/level.h>
#include <meios/diagnostic/completeness.h>
#include <meios/diagnostic/missing_asset.h>
#include <meios/diagnostic/diagnostic_code.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <filesystem>

using asset_places_fixture::only;
using asset_places_fixture::attempt;
using asset_origin_fixture::mesh;
using asset_origin_fixture::mesh_of;
using asset_origin_fixture::link_of;
using asset_origin_fixture::joined_to;
using flatten_rebased_fixture::flattened;
using flatten_rebased_fixture::names_a_temporary_directory;
using served_document_fixture::entry;
using served_document_fixture::layered;
using served_document_fixture::writing;
using served_document_fixture::written;

namespace
{

struct call_sink
{
    void on_robot(const meios::robot_info &robot)
    {
        calls.push_back("robot " + robot.name);
    }
    void on_material(const meios::material<double> &one)
    {
        calls.push_back("material " + one.name);
    }
    void on_link(const meios::link<double> &one)
    {
        calls.push_back("link " + one.name);
    }
    void on_joint(const meios::joint<double> &one)
    {
        calls.push_back("joint " + one.name);
    }
    void finish()
    {
        calls.push_back("finish");
    }

    std::vector<std::string> calls;
};

const meios::served_reference top{"p", "urdf/top.urdf"};

}

TEST_CASE("load_into hands a sink the calls a path gives for the same document", "[urdf][load][load_into][source][served]")
{
    const include_tree::tree held;
    const std::vector<entry> pair{{"p", "urdf/top.urdf", include_tree::robot(link_of("a", mesh("a.stl")) + joined_to("a", "b") + "<link name=\"b\"/>")}, {"p", "urdf/a.stl", "mesh"}};
    layered layers;
    layers.memory(pair);
    call_sink served;
    call_sink named;
    const meios::load_summary ours   = meios::load_into(top, meios::load_options{}, layers.sources(), served, layers.log());
    const meios::load_summary theirs = meios::load_into(written(held, "R", pair) / "p/urdf/top.urdf", meios::load_options{}, layers.sources(), named, layers.log());

    CHECK(served.calls.size() == 5);
    CHECK(served.calls == named.calls);
    CHECK(ours.claims == meios::all_claims);
    CHECK(theirs.claims == meios::all_claims);

    call_sink untouched;
    CHECK(meios::load_into(meios::served_reference{"p", "absent"}, meios::load_options{}, layers.sources(), untouched, layers.log()).claims == meios::completeness::none);
    CHECK(untouched.calls.empty());
}

TEST_CASE("the caller's arguments and package roots act on a served document", "[urdf][load][source][served]")
{
    const include_tree::tree held;
    const std::string absolute = held.write("roots/q/a.stl", "granted").generic_string();
    layered layers;
    layers.memory({{"p", "urdf/top.xacro", include_tree::robot("<xacro:arg name=\"n\" default=\"unset\"/>" + link_of("$(arg n)", mesh(absolute)))}});
    const meios::served_reference expanded{"p", "urdf/top.xacro"};
    meios::load_options opts;
    opts.args = {{"n", "given"}};
    CHECK(only(layers.load(expanded, opts), meios::level::error, meios::diagnostic_code::uncontained_asset));

    opts.package_roots = {held.root() / "roots"};
    CHECK(mesh_of(held, layers.load(expanded, opts).loaded, "given") == "roots/q/a.stl");
}

TEST_CASE("the missing-asset policy grades what the serving layer lacks and the message names the package", "[urdf][load][source][served]")
{
    layered layers;
    layers.memory({{"p", "urdf/top.urdf", writing("a.stl")}});
    meios::load_options opts;
    const attempt failed = layers.load(top, opts);
    CHECK_FALSE(failed.loaded.has_value());
    REQUIRE(only(failed, meios::level::error, meios::diagnostic_code::unresolved_asset));
    CHECK(failed.records.front().message.find("'urdf' of the package 'p'") != std::string::npos);

    opts.on_missing = meios::missing_asset::warn;
    CHECK(only(layers.load(top, opts), meios::level::warn, meios::diagnostic_code::unresolved_asset));

    opts.on_missing       = meios::missing_asset::skip;
    const attempt skipped = layers.load(top, opts);
    REQUIRE(skipped.loaded.has_value());
    CHECK(skipped.records.empty());
    CHECK(skipped.loaded->claims == (meios::all_claims & ~meios::completeness::deployment_complete));
}

TEST_CASE("a mesh of a served top-level document climbing out of its package refuses", "[urdf][load][source][served][containment]")
{
    layered layers;
    layers.memory({{"p", "urdf/top.urdf", writing("../../q/a.stl")}, {"q", "a.stl", "layer"}});
    const attempt made = layers.load(top);

    CHECK_FALSE(made.loaded.has_value());
    CHECK(only(made, meios::level::error, meios::diagnostic_code::uncontained_asset));
}

TEST_CASE("an included mesh missing in its layer is graded as missing although it would climb out of the package from the top-level document", "[urdf][load][source][served]")
{
    layered layers;
    layers.memory({{"p", "top.xacro", include_tree::robot(include_tree::include("parts/part.xacro"))}, {"p", "parts/part.xacro", writing("../meshes/a.stl")}});
    meios::load_options opts;
    opts.on_missing = meios::missing_asset::warn;
    CHECK(only(layers.load(meios::served_reference{"p", "top.xacro"}, opts), meios::level::warn, meios::diagnostic_code::unresolved_asset));
}

TEST_CASE("the directory command in a document served as bytes writes its temporary copy's directory into the model, with no warning", "[urdf][load][flatten][source][served]")
{
    const std::string plugin = "<gazebo><plugin name=\"c\"><file>$(dirname)/c.yaml</file></plugin></gazebo>";
    const std::vector<entry> served{{"p", "top.xacro", include_tree::robot(link_of("a", mesh("$(dirname)/a.stl")) + plugin)}, {"p", "a.stl", "layer"}};
    const meios::served_reference expanded{"p", "top.xacro"};
    layered layers;
    layers.memory(served);
    CHECK(only(layers.load(expanded), meios::level::error, meios::diagnostic_code::unresolved_asset));

    REQUIRE(layers.sources().locate("p", "a.stl", layers.log()).has_value());
    const attempt made = layers.load(expanded);
    CHECK(made.records.empty());
    CHECK(flatten_rebased_fixture::contents(made) == std::vector<std::string>{"layer"});
    CHECK(names_a_temporary_directory(flatten_rebased_fixture::texts(made).front()));
    const std::string text = flattened(made);
    CHECK(names_a_temporary_directory(text.substr(text.find("<gazebo>"))));
}

#ifdef MEIOS_HAS_YAML

TEST_CASE("a relative auxiliary document of a document served as bytes is read beside its temporary copy, a package one from the layer", "[urdf][load][yaml][source][served]")
{
    const std::vector<entry> relative{{"p", "top.xacro", include_tree::robot("<link name=\"${xacro.load_yaml('v.yaml')['name']}\"/>")}, {"p", "v.yaml", "name: read\n"}};
    const meios::served_reference expanded{"p", "top.xacro"};
    layered layers;
    layers.memory(relative);
    CHECK_FALSE(layers.load(expanded).loaded.has_value());
    REQUIRE(layers.sources().locate("p", "v.yaml", layers.log()).has_value());
    CHECK(layers.load(expanded).loaded.has_value());

    layered packaged;
    packaged.memory({{"p", "top.xacro", include_tree::robot("<link name=\"${xacro.load_yaml('package://p/v.yaml')['name']}\"/>")}, relative.back()});
    CHECK(packaged.load(expanded).loaded.has_value());
}

#endif
