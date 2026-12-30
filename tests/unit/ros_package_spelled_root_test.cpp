#include "xacro_include_tree.h"
#include "load_beside_root_fixture.h"

#include <meios/ros/ros_package_source.h>

#include <meios/urdf.h>

#include <meios/io/source_stack.h>

#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/diagnostic_code.h>
#include <meios/diagnostic/capturing_log_sink.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstdint>
#include <utility>
#include <filesystem>

using beside_root_fixture::loads_link;
using beside_root_fixture::load_outcome;
using beside_root_fixture::resolves_to;
using beside_root_fixture::mesh_document;

namespace
{

using paths = std::vector<std::filesystem::path>;

std::filesystem::path package_files(const include_tree::tree &held, const std::string &directory)
{
    held.write(directory + "/urdf/c.xacro", include_tree::robot("<link name=\"from_c\"/>"));
    held.write(directory + "/config/v.yaml", "name: y_v\n");
    return held.write(directory + "/meshes/a.stl", "solid a\nendsolid a\n");
}

std::filesystem::path entry_package(const include_tree::tree &held)
{
    held.write("ws/src/grp/p/package.xml", "<package><name>p</name></package>");
    return package_files(held, "ws/src/grp/p");
}

std::filesystem::path prefix_package(const include_tree::tree &held)
{
    held.write("install/share/ament_index/resource_index/packages/p", "");
    return package_files(held, "install/share/p");
}

// The crawl resolves a relative entry when the layer is built, so the working directory is set first.
load_outcome load_through(const std::filesystem::path &here, const std::filesystem::path &document, paths entries, paths prefixes)
{
    const include_tree::working_directory at(here);
    meios::log_sink silent;
    meios::capturing_log_sink log{silent};
    meios::source_stack sources{meios::ros_package_source(std::move(entries), std::move(prefixes), log)};
    return meios::load_urdf(document, meios::urdf_load_options{}, sources, log);
}

std::filesystem::path include_document(const include_tree::tree &held)
{
    return held.write("doc/include.xacro", include_tree::robot("<xacro:include filename=\"$(find p)/urdf/c.xacro\"/>"));
}

const load_outcome &shown(const load_outcome &loaded)
{
    if(!loaded)
        UNSCOPED_INFO(static_cast<std::int32_t>(loaded.error().code) << ": " << loaded.error().message);
    return loaded;
}

bool refused_with(const load_outcome &loaded, meios::diagnostic_code code)
{
    return !shown(loaded) && loaded.error().code == code;
}

}

TEST_CASE("a find-led mesh through a ROS layer whose package path entry is relative or the working directory resolves the file its include reads", "[ros][load][mesh][layer]")
{
    const include_tree::tree held;
    const std::filesystem::path mesh     = entry_package(held);
    const std::filesystem::path meshed   = mesh_document(held, "$(find p)/meshes/a.stl");
    const std::filesystem::path included = include_document(held);
    for(const auto &[here, entry] : {std::pair{held.root(), std::filesystem::path("ws/src")}, std::pair{held.root() / "ws" / "src", std::filesystem::path(".")}})
    {
        INFO("entry " << entry << " from " << here);
        CHECK(resolves_to(shown(load_through(here, meshed, {entry}, {})), mesh));
        CHECK(loads_link(load_through(here, included, {entry}, {}), "from_c"));
    }
}

TEST_CASE("a find-led mesh through a ROS layer whose ament prefix is relative resolves the file the find's directory holds", "[ros][load][mesh][layer]")
{
    const include_tree::tree held;
    const std::filesystem::path mesh = prefix_package(held);
    CHECK(resolves_to(shown(load_through(held.root(), mesh_document(held, "$(find p)/meshes/a.stl"), {}, {"install"})), mesh));
    CHECK(loads_link(load_through(held.root(), include_document(held), {}, {"install"}), "from_c"));
}

TEST_CASE("a relative mesh text a relative ROS package path entry does not lead is not read under the entry, and a climb landing under the entry resolves", "[ros][load][mesh][layer]")
{
    const include_tree::tree held;
    const std::filesystem::path mesh = entry_package(held);
    CHECK(resolves_to(load_through(held.root(), mesh_document(held, "../ws/src/grp/p/meshes/a.stl"), {"ws/src"}, {}), mesh));
    CHECK(refused_with(load_through(held.root(), mesh_document(held, "src/grp/p/meshes/a.stl"), {"ws/src"}, {}), meios::diagnostic_code::unresolved_asset));
}

TEST_CASE("a relative mesh text written with a leading dot that names no package directory is not read under a ROS package path entry spelled as the working directory",
          "[ros][load][mesh][layer]")
{
    const include_tree::tree held;
    entry_package(held);
    held.write("ws/src/meshes/a.stl", "solid m\nendsolid m\n");
    const std::filesystem::path here = held.root() / "ws" / "src";
    CHECK(refused_with(load_through(here, mesh_document(held, "./meshes/a.stl"), {"."}, {}), meios::diagnostic_code::unresolved_asset));
}

TEST_CASE("a relative mesh text written with a leading dot is led by a ROS package path entry spelled as the working directory where it names a package directory "
          "holding a manifest.xml",
          "[ros][load][mesh][layer]")
{
    const include_tree::tree held;
    held.write("ws/src/grp/p/manifest.xml", "<package><name>p</name></package>");
    const std::filesystem::path mesh = package_files(held, "ws/src/grp/p");
    const std::filesystem::path here = held.root() / "ws" / "src";
    CHECK(resolves_to(shown(load_through(here, mesh_document(held, "./grp/p/meshes/a.stl"), {"."}, {})), mesh));
}

#ifdef MEIOS_HAS_YAML

TEST_CASE("a find-led auxiliary document through a ROS layer whose package path entry is relative is looked for beside the document that reads it only, "
          "and reads through an absolute entry",
          "[ros][load][yaml][layer]")
{
    const include_tree::tree held;
    entry_package(held);
    const std::filesystem::path document = beside_root_fixture::yaml_document(held, "doc/auxiliary.xacro", "$(find p)/config/v.yaml");
    CHECK(refused_with(load_through(held.root(), document, {"ws/src"}, {}), meios::diagnostic_code::unresolved_asset));
    CHECK(loads_link(load_through(held.root(), document, {held.root() / "ws" / "src"}, {}), "y_v"));
}

#endif

TEST_CASE("a find-led include and mesh through a ROS_PACKAGE_PATH entry spelled as the working directory, which is itself the package, read the package's files and "
          "not same-named files beside the document",
          "[ros][load][mesh][layer][discovery]")
{
    const include_tree::tree held;
    held.write("p/package.xml", "<package><name>p</name></package>");
    const std::filesystem::path mesh = package_files(held, "p");
    held.write("doc/urdf/c.xacro", include_tree::robot("<link name=\"from_decoy\"/>"));
    held.write("doc/meshes/a.stl", "solid decoy\nendsolid decoy\n");
    const std::filesystem::path here = held.root() / "p";
    CHECK(loads_link(shown(load_through(here, include_document(held), {"."}, {})), "from_c"));
    CHECK(resolves_to(shown(load_through(here, mesh_document(held, "$(find p)/meshes/a.stl"), {"."}, {})), mesh));
}
