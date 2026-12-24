#include "xacro_include_tree.h"
#include "bundle_closure_probe.h"

#include <meios/io.h>
#include <meios/bundle.h>

#include <meios/diagnostic/diagnostic_code.h>
#include <meios/diagnostic/capturing_log_sink.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <algorithm>
#include <filesystem>

namespace
{

// A bundle called arm, as the package it is made from is. Every mesh in it names x.mtl beside it, unless told otherwise.
struct arm_bundle
{
    arm_bundle(meios::source_stack &sources, const std::vector<meios::reference_record> &meshes, const std::string &named = "x.mtl")
            : silent()
            , log(silent)
            , builder("arm", meios::collision_options{false}, sources, log)
    {
        int dispatches = 0;
        meios::scanner_registry registry;
        registry.register_scanner("obj", meios::scanner_handle{asset_probe::child_scanner{{named}, dispatches}});
        for(const meios::reference_record &mesh : meshes)
            builder.add_reference(mesh);
        builder.close_over(registry);
    }

    meios::log_sink silent;
    meios::capturing_log_sink log;
    meios::manifest_builder builder;
};

meios::reference_record mesh(const std::string &reference, const std::filesystem::path &file)
{
    return {reference, std::filesystem::canonical(file).string(), false};
}

bool copies(const arm_bundle &made, const std::filesystem::path &file)
{
    return std::ranges::any_of(made.builder.manifest().entries, [&](const meios::bundle_entry &one) { return std::filesystem::equivalent(one.copy_source, file); });
}

void copies_both(const arm_bundle &made, const std::filesystem::path &child)
{
    CHECK(made.builder.manifest().entries.size() == 2);
    CHECK(copies(made, child));
    CHECK(made.builder.manifest().unresolved.empty());
    CHECK(made.log.size() == 0);
}

void reports_the_child(const arm_bundle &made)
{
    CHECK(made.builder.manifest().unresolved == std::vector<std::string>{"package://arm/meshes/x.mtl"});
    REQUIRE(made.log.size() == 1);
    CHECK(made.log.records().front().code == meios::diagnostic_code::unresolved_asset);
}

}

TEST_CASE("a file a relative mesh names is not taken from another place in a package of the bundle's name", "[bundle][closure]")
{
    const include_tree::tree held;
    const std::filesystem::path obj     = held.write("ws/arm/urdf/meshes/x.obj", "");
    const std::filesystem::path another = held.write("ws/arm/meshes/x.mtl", "another");
    held.write("ws/arm/urdf/meshes/x.mtl", "beside");
    meios::log_sink silent;
    meios::source_stack sources{meios::directory_source{held.root() / "ws", silent}};

    const arm_bundle relative(sources, {mesh("meshes/x.obj", obj)});
    CHECK(relative.builder.manifest().entries.size() == 1);
    reports_the_child(relative);

    copies_both(arm_bundle(sources, {mesh("meshes/x.obj", obj)}, "package://arm/meshes/x.mtl"), another);
}

TEST_CASE("a file beside a relative mesh is bundled where the document lies at the root of a package of the bundle's name", "[bundle][closure]")
{
    const include_tree::tree held;
    const std::filesystem::path obj   = held.write("ws/arm/meshes/x.obj", "");
    const std::filesystem::path child = held.write("ws/arm/meshes/x.mtl", "beside");
    meios::log_sink silent;
    meios::source_stack sources{meios::directory_source{held.root() / "ws", silent}};
    copies_both(arm_bundle(sources, {mesh("meshes/x.obj", obj)}), child);

    meios::memory_source bytes{silent};
    bytes.add("arm", "meshes/x.obj", "").add("arm", "meshes/x.mtl", "served");
    meios::source_stack served{std::move(bytes)};
    const std::filesystem::path scratch = served.locate("arm", "meshes/x.obj", silent)->path();
    copies_both(arm_bundle(served, {mesh("meshes/x.obj", scratch)}), scratch.parent_path() / "x.mtl");
}

TEST_CASE("a mesh and the file it names are bundled through links that lead to two directories", "[bundle][closure][link]")
{
    const include_tree::tree held;
    const std::filesystem::path obj    = held.write("ws/store/1/x.obj", "");
    const std::filesystem::path child  = held.write("ws/store/2/x.mtl", "beside");
    const std::filesystem::path meshes = held.root() / "ws/arm/meshes";
    std::filesystem::create_directories(meshes);
    if(!include_tree::linked(obj, meshes / "x.obj") || !include_tree::linked(child, meshes / "x.mtl"))
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }
    meios::log_sink silent;
    meios::source_stack sources{meios::directory_source{held.root() / "ws", silent}};

    copies_both(arm_bundle(sources, {mesh("meshes/x.obj", obj)}), child);
}

TEST_CASE("a link in the package that leads to a relative mesh does not make the package's file the mesh's own", "[bundle][closure][link]")
{
    const include_tree::tree held;
    const std::filesystem::path obj = held.write("ws/arm/urdf/meshes/x.obj", "");
    held.write("ws/arm/urdf/meshes/x.mtl", "beside");
    held.write("ws/arm/meshes/x.mtl", "another");
    if(!include_tree::linked(obj, held.root() / "ws/arm/meshes/x.obj"))
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }
    meios::log_sink silent;
    meios::source_stack sources{meios::directory_source{held.root() / "ws", silent}};

    const arm_bundle made(sources, {mesh("meshes/x.obj", obj)});
    CHECK(made.builder.manifest().entries.size() == 1);
    reports_the_child(made);
}

TEST_CASE("a mesh of the package and a relative one naming one text each get their own answer, in either order", "[bundle][closure]")
{
    const include_tree::tree held;
    const std::filesystem::path relative = held.write("ws/arm/urdf/meshes/x.obj", "");
    const std::filesystem::path packaged = held.write("ws/arm/meshes/y.obj", "");
    const std::filesystem::path child    = held.write("ws/arm/meshes/x.mtl", "the package's");
    meios::log_sink silent;
    meios::source_stack sources{meios::directory_source{held.root() / "ws", silent}};
    std::vector<meios::reference_record> meshes{mesh("package://arm/meshes/y.obj", packaged), mesh("meshes/x.obj", relative)};

    for(const bool reversed : {false, true})
    {
        INFO(reversed);
        const arm_bundle made(sources, meshes);
        CHECK(made.builder.manifest().entries.size() == 3);
        CHECK(copies(made, child));
        reports_the_child(made);
        std::ranges::reverse(meshes);
    }
}

TEST_CASE("a file a package mesh names beside it is not taken from a higher layer's package of the bundle's name", "[bundle][closure]")
{
    const include_tree::tree held;
    const std::filesystem::path obj = held.write("under/arm/meshes/x.obj", "");
    held.write("under/arm/meshes/x.mtl", "beside");
    held.write("over/arm/meshes/x.mtl", "another");
    meios::log_sink silent;
    meios::source_stack sources{meios::directory_source{held.root() / "over", silent}, meios::directory_source{held.root() / "under", silent}};

    const arm_bundle made(sources, {mesh("package://arm/meshes/x.obj", obj)});

    CHECK(made.builder.manifest().entries.size() == 1);
    CHECK(made.builder.manifest().unresolved == std::vector<std::string>{"package://arm/meshes/x.mtl"});
}
