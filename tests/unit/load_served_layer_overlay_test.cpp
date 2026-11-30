#include "xacro_include_tree.h"
#include "load_beside_root_fixture.h"

#include <meios/urdf.h>

#include <meios/io/source_stack.h>
#include <meios/io/memory_source.h>
#include <meios/io/directory_source.h>

#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/capturing_log_sink.h>

#include <catch2/catch_test_macros.hpp>

#include <utility>
#include <filesystem>

using beside_root_fixture::load_outcome;
using beside_root_fixture::resolves_to;
using beside_root_fixture::mesh_document;

namespace
{

// The directory layer's root is also a package root, as a load given no stack configures it: an
// absolute asset path is contained only under the configured roots.
load_outcome load_overlaid(const include_tree::tree &held, const std::filesystem::path &document)
{
    meios::log_sink silent;
    meios::capturing_log_sink log{silent};
    meios::memory_source memory{log};
    memory.add("p", "meshes/a.stl", "solid memory\nendsolid memory\n");
    memory.add("p", "v.yaml", "name: memory_v\n");
    meios::source_stack sources{std::move(memory), meios::directory_source{held.root() / "root", log}};
    meios::load_options opts;
    opts.package_roots = {held.root() / "root"};
    return meios::load(document, opts, sources, log);
}

}

TEST_CASE("a find-led mesh under a memory layer above the find's layer resolves the directory layer's file", "[urdf][load][mesh][source]")
{
    const include_tree::tree held;
    const std::filesystem::path mesh = held.write("root/p/meshes/a.stl", "solid directory\nendsolid directory\n");

    CHECK(resolves_to(load_overlaid(held, mesh_document(held, "$(find p)/meshes/a.stl")), mesh));
}

#ifdef MEIOS_HAS_YAML

TEST_CASE("a find-led auxiliary document under a memory layer above the find's layer reads the directory layer's file", "[urdf][load][yaml][source]")
{
    const include_tree::tree held;
    held.write("root/p/v.yaml", "name: directory_v\n");
    const std::filesystem::path document = beside_root_fixture::yaml_document(held, "doc/aux.xacro", "$(find p)/v.yaml");

    CHECK(beside_root_fixture::loads_link(load_overlaid(held, document), "directory_v"));
}

#endif
