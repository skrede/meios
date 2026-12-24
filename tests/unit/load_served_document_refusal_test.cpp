#include "xacro_include_tree.h"
#include "load_asset_places_fixture.h"
#include "load_served_document_fixture.h"

#include <meios/urdf.h>

#include <meios/io/served_reference.h>

#include <meios/diagnostic/level.h>
#include <meios/diagnostic/diagnostic_code.h>
#include <meios/diagnostic/captured_diagnostic.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <algorithm>
#include <filesystem>
#include <string_view>

using asset_places_fixture::only;
using asset_places_fixture::attempt;
using asset_places_fixture::load_noted;
using served_document_fixture::entry;
using served_document_fixture::layered;
using served_document_fixture::writing;
using served_document_fixture::mesh_bytes;

namespace
{

void refuses(const attempt &made, const meios::served_reference &asked, meios::diagnostic_code code)
{
    INFO(asked.package << " / " << asked.relative);
    REQUIRE_FALSE(made.loaded.has_value());
    const meios::load_error &error = made.loaded.error();
    INFO(error.message);
    CHECK(error.code == code);
    CHECK(error.loc.file == std::filesystem::path(asked.package + "/" + asked.relative));
    CHECK(error.loc.line == 0);
    REQUIRE(std::ranges::count(error.diagnostics, code, &meios::captured_diagnostic::code) == 1);
    CHECK(error.diagnostics.back().code == code);
    CHECK(error.diagnostics.back().loc.file == error.loc.file);
}

const meios::served_reference top{"p", "urdf/top.urdf"};

}

TEST_CASE("a malformed served reference refuses before any layer is asked", "[urdf][load][source][served]")
{
    layered layers;
    layers.memory({{"p", "a", writing("a.stl")}});
    for(const meios::served_reference &asked : {meios::served_reference{"", "a"}, {"..", "a"}, {"p/q", "a"}, {"p", ""}, {"p", "/a"}})
        refuses(layers.load(asked), asked, meios::diagnostic_code::malformed_asset_uri);
}

TEST_CASE("a served document no layer holds refuses as one that cannot be opened", "[urdf][load][source][served]")
{
    const include_tree::tree held;
    layered layers;
    layers.memory({{"q", "urdf/top.urdf", writing("a.stl")}}).directory(held.root());
    refuses(layers.load(top), top, meios::diagnostic_code::cannot_open);

    layered none;
    refuses(none.load(top), top, meios::diagnostic_code::cannot_open);
}

TEST_CASE("a served reference climbing out of its package refuses though a layer holds the file", "[urdf][load][source][served][containment]")
{
    layered layers;
    layers.memory({{"q", "top.urdf", include_tree::robot("<link name=\"a\"/>")}});
    const meios::served_reference asked{"p", "../q/top.urdf"};
    refuses(layers.load(asked), asked, meios::diagnostic_code::uncontained_asset);
}

TEST_CASE("a served directory refuses as one that cannot be opened", "[urdf][load][source][served]")
{
    const include_tree::tree held;
    held.write("R/p/urdf/top.urdf/inner", "");
    layered layers;
    layers.directory(held.root() / "R");
    refuses(layers.load(top), top, meios::diagnostic_code::cannot_open);
}

TEST_CASE("a served document linked out of its directory layer refuses though a lower layer holds one", "[urdf][load][source][served][containment][link]")
{
    const include_tree::tree held;
    const include_tree::tree outside;
    std::filesystem::create_directories(held.root() / "R/p/urdf");
    if(!include_tree::linked(outside.write("top.urdf", writing("a.stl")), held.root() / "R/p/urdf/top.urdf"))
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }
    layered layers;
    layers.directory(held.root() / "R").memory({{"p", "urdf/top.urdf", include_tree::robot("<link name=\"a\"/>")}});
    refuses(layers.load(top), top, meios::diagnostic_code::uncontained_asset);
}

TEST_CASE("a served document a higher layer fails on loads from the lower layer with one warning naming the layer", "[urdf][load][source][served][link]")
{
    const include_tree::tree held;
    const std::filesystem::path loop = held.root() / "R/p/urdf/top.urdf";
    std::filesystem::create_directories(loop.parent_path());
    if(!include_tree::linked(loop, loop))
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }

    layered failing;
    failing.directory(held.root() / "R");
    const attempt alone = failing.load(top);
    refuses(alone, top, meios::diagnostic_code::cannot_open);
    CHECK(alone.loaded.error().cause.has_value());

    layered layers;
    layers.directory(held.root() / "R").memory({{"p", "urdf/top.urdf", writing("a.stl")}, {"p", "urdf/a.stl", "lower"}});
    const attempt made = layers.load(top);
    CHECK(mesh_bytes(made, "a") == "lower");
    REQUIRE(only(made, meios::level::warn, meios::diagnostic_code::unresolved_asset));
    CHECK(made.records.front().message.find("layer 0") != std::string::npos);
    CHECK(made.records.front().loc.file == std::filesystem::path("p/urdf/top.urdf"));
}

TEST_CASE("a served text that is no description refuses with the code a path gives", "[urdf][load][source][served]")
{
    const include_tree::tree held;
    for(const std::string_view text : {"<robot", "<sdf/>", "", "<robot name=\"r\"><link/></robot>"})
    {
        layered layers;
        layers.memory({{"p", "urdf/top.urdf", std::string(text)}});
        const attempt served = layers.load(top);
        const attempt named  = load_noted(held.write("top.urdf", text));
        REQUIRE_FALSE(served.loaded.has_value());
        REQUIRE_FALSE(named.loaded.has_value());
        CHECK(served.loaded.error().code == named.loaded.error().code);
        CHECK(served.loaded.error().message == named.loaded.error().message);
    }
}
