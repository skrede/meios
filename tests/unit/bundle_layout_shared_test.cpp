#include "xacro_include_tree.h"
#include "bundle_reload_fixture.h"
#include "bundle_scanner_fixture.h"

#include <meios/io.h>
#include <meios/bundle.h>

#include <meios/diagnostic/capturing_log_sink.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <filesystem>

using bundle_reload::meshes;
using bundle_reload::mesh_bytes;
using bundle_reload::round_trip;
using bundle_reload::bundle_and_load;
using bundle_reload::mesh_references;

namespace
{

struct planned
{
    explicit planned(const std::vector<meios::reference_record> &references)
            : silent()
            , log(silent)
            , sources()
            , builder("bun", meios::collision_options{false}, sources, log)
    {
        for(const meios::reference_record &reference : references)
            builder.add_reference(reference);
    }

    meios::log_sink silent;
    meios::capturing_log_sink log;
    meios::source_stack sources;
    meios::manifest_builder builder;
};

// One error naming the text or destination in dispute and both files; the first file keeps its copy and its rewrite.
void refuses_the_second(const planned &plan, const std::string &disputed, const std::filesystem::path &first, const std::filesystem::path &second)
{
    CHECK(plan.builder.status() == meios::emit_status::package_collision);
    CHECK(plan.log.errors() == 1);
    REQUIRE(plan.log.first().has_value());
    for(const std::string &named : {disputed, first.generic_string(), second.generic_string()})
        CHECK(plan.log.first()->message.find("'" + named + "'") != std::string::npos);
    REQUIRE(plan.builder.manifest().entries.size() == 1);
    CHECK(plan.builder.manifest().entries.front().copy_source == first);
    REQUIRE(plan.builder.rewrites().size() == 1);
    CHECK(plan.builder.rewrites().begin()->second == plan.builder.manifest().entries.front().rewritten_uri);
}

}

TEST_CASE("a file named by a climbing path and by a package reference is copied once and both name the copy", "[bundle][layout]")
{
    const include_tree::tree held;
    held.write("root/pkg/meshes/a.stl", "shared");

    const round_trip trip = bundle_and_load(held, meshes({"../pkg/meshes/a.stl", "package://pkg/meshes/a.stl"}));

    CHECK(trip.out.status == meios::emit_status::ok);
    REQUIRE(trip.manifest.entries.size() == 1);
    REQUIRE(trip.reloaded.has_value());
    const std::string copy = trip.manifest.entries.front().rewritten_uri;
    CHECK(mesh_references(trip.reloaded) == std::vector<std::string>{copy, copy});
    CHECK(mesh_bytes(trip.reloaded) == std::vector<std::string>{"shared", "shared"});
}

TEST_CASE("a file named by both package schemes is copied once under the package's name", "[bundle][layout]")
{
    const include_tree::tree held;
    held.write("root/p/m.stl", "shared");

    const round_trip trip = bundle_and_load(held, meshes({"package://p/m.stl", "model://p/m.stl"}));

    CHECK(trip.out.status == meios::emit_status::ok);
    REQUIRE(trip.manifest.entries.size() == 1);
    CHECK(trip.manifest.entries.front().dest_relative == "meshes/p/m.stl");
    REQUIRE(trip.reloaded.has_value());
    CHECK(mesh_references(trip.reloaded) == std::vector<std::string>{"package://bun/meshes/p/m.stl", "package://bun/meshes/p/m.stl"});
}

TEST_CASE("relative references with dot elements bundle beside a plain one and are written without them", "[bundle][layout]")
{
    const include_tree::tree held;
    held.write("root/urdf/meshes/a.stl", "first");
    held.write("root/urdf/meshes/b.stl", "second");
    held.write("root/urdf/meshes/c.stl", "third");
    std::filesystem::create_directories(held.root() / "root/urdf/sub");

    const round_trip trip = bundle_and_load(held, meshes({"./meshes/a.stl", "sub/../meshes/b.stl", "meshes/c.stl"}));

    CHECK(trip.out.status == meios::emit_status::ok);
    REQUIRE(trip.reloaded.has_value());
    const std::string shared = "package://bun/meshes/bun/meshes/";
    CHECK(mesh_references(trip.reloaded) == std::vector<std::string>{shared + "a.stl", shared + "b.stl", shared + "c.stl"});
    CHECK(mesh_bytes(trip.reloaded) == std::vector<std::string>{"first", "second", "third"});
}

// A layer written by a caller may answer with the link it was asked for rather than with the file behind it.
TEST_CASE("a file reached through a symbolic link and by its real path is one file", "[bundle][layout]")
{
    const include_tree::tree held;
    const std::filesystem::path real = held.write("ws/p/meshes/a.stl", "one");
    if(!include_tree::linked(held.root() / "ws", held.root() / "link"))
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }
    const std::filesystem::path link = held.root() / "link/p/meshes/a.stl";

    const planned plan({mesh_ref("package://p/meshes/a.stl", link.string()), mesh_ref("package://p/meshes/a.stl", real.string()), mesh_ref("../p/meshes/a.stl", real.string())});

    CHECK(plan.builder.status() == meios::emit_status::ok);
    CHECK(plan.log.size() == 0);
    CHECK(plan.builder.manifest().entries.size() == 1);
    REQUIRE(plan.builder.rewrites().size() == 2);
    for(const auto &[text, uri] : plan.builder.rewrites())
        CHECK(uri == "package://bun/meshes/p/meshes/a.stl");
}

TEST_CASE("a second file for a destination already taken refuses the bundle", "[bundle][layout][collision]")
{
    const include_tree::tree held;
    const std::filesystem::path root   = std::filesystem::canonical(held.root());
    const std::filesystem::path first  = root / "p/m.stl";
    const std::filesystem::path second = root / "p/deep/down/m.stl";

    const planned plan({mesh_ref("package://p/m.stl", first.string()), mesh_ref("package://p/link/../m.stl", second.string())});

    refuses_the_second(plan, "meshes/p/m.stl", first, second);
}

TEST_CASE("one text that stands for two files refuses the bundle", "[bundle][layout][collision]")
{
    const include_tree::tree held;
    const std::filesystem::path root   = std::filesystem::canonical(held.root());
    const std::filesystem::path first  = root / "arm/meshes/a.stl";
    const std::filesystem::path second = root / "leg/meshes/a.stl";

    for(const std::string text : {"meshes/a.stl", "../meshes/a.stl"})
    {
        INFO(text);
        const planned plan({mesh_ref(text, first.string()), mesh_ref(text, second.string())});
        refuses_the_second(plan, text, first, second);
    }
}
