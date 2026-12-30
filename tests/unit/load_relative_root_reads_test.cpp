#include "xacro_include_tree.h"
#include "load_beside_root_fixture.h"

#include <meios/urdf.h>

#include <meios/diagnostic/diagnostic_code.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <variant>
#include <filesystem>

using beside_root_fixture::loads_link;
using beside_root_fixture::load_outcome;
using beside_root_fixture::resolves_to;
using beside_root_fixture::mesh_document;

namespace
{

std::filesystem::path package_in(const include_tree::tree &held)
{
    held.write("R/p/package.xml", "<package format=\"3\"><name>p</name></package>\n");
    held.write("R/p/config/v.yaml", "name: found\n");
    return held.write("R/p/meshes/a.stl", "solid a\nendsolid a\n");
}

load_outcome load_from(const include_tree::tree &held, const std::filesystem::path &document, const std::filesystem::path &root)
{
    const include_tree::working_directory here(held.root());
    meios::urdf_load_options opts;
    opts.package_roots = {root};
    return meios::load_urdf(document, opts);
}

std::string written_filename(const load_outcome &loaded)
{
    if(!loaded.has_value() || loaded->robot.links.size() != 1 || loaded->robot.links[0].visuals.size() != 1)
        return {};
    const auto *mesh = std::get_if<meios::mesh<>>(&loaded->robot.links[0].visuals[0].geom.shape);
    return mesh == nullptr ? std::string{} : mesh->filename;
}

bool refused_with(const load_outcome &loaded, meios::diagnostic_code code)
{
    if(loaded.has_value())
        return false;
    UNSCOPED_INFO(loaded.error().message);
    return loaded.error().code == code;
}

}

TEST_CASE("a mesh the find writes under a relative root reads under that root from a document outside the working directory", "[urdf][load][mesh][find]")
{
    const include_tree::tree held;
    const std::filesystem::path mesh     = package_in(held);
    const std::filesystem::path document = mesh_document(held, "$(find p)/meshes/a.stl");

    const load_outcome loaded = load_from(held, document, "R");
    CHECK(resolves_to(loaded, mesh));
    CHECK(written_filename(loaded) == "R/p/meshes/a.stl");
}

TEST_CASE("a mesh the find writes under a relative root reads the copy beside the document where one is there", "[urdf][load][mesh][find]")
{
    const include_tree::tree held;
    package_in(held);
    const std::filesystem::path beside   = held.write("doc/R/p/meshes/a.stl", "solid beside\nendsolid beside\n");
    const std::filesystem::path document = mesh_document(held, "$(find p)/meshes/a.stl");

    CHECK(resolves_to(load_from(held, document, "R"), beside));
}

TEST_CASE("a relative mesh no relative root leads reads beside its document", "[urdf][load][mesh]")
{
    const include_tree::tree held;
    package_in(held);
    const std::filesystem::path beside   = held.write("doc/meshes/b.stl", "solid b\nendsolid b\n");
    const std::filesystem::path document = mesh_document(held, "meshes/b.stl");

    CHECK(resolves_to(load_from(held, document, "R"), beside));
}

TEST_CASE("a relative mesh that exists neither beside its document nor under the root leading it is unresolved", "[urdf][load][mesh]")
{
    const include_tree::tree held;
    package_in(held);

    for(const std::string filename : {"meshes/none.stl", "$(find p)/meshes/none.stl"})
    {
        INFO(filename);
        CHECK(refused_with(load_from(held, mesh_document(held, filename), "R"), meios::diagnostic_code::unresolved_asset));
    }
}

#ifdef MEIOS_HAS_YAML

TEST_CASE("an auxiliary document the find writes under a relative root refuses from a document outside the working directory", "[urdf][load][yaml][find]")
{
    const include_tree::tree held;
    package_in(held);
    const std::filesystem::path document = beside_root_fixture::yaml_document(held, "doc/auxiliary.xacro", "$(find p)/config/v.yaml");

    CHECK(refused_with(load_from(held, document, "R"), meios::diagnostic_code::unresolved_asset));
}

TEST_CASE("an auxiliary document the find writes loads when the package root is given absolute", "[urdf][load][yaml][find]")
{
    const include_tree::tree held;
    package_in(held);
    const std::filesystem::path document = beside_root_fixture::yaml_document(held, "doc/auxiliary.xacro", "$(find p)/config/v.yaml");

    CHECK(loads_link(load_from(held, document, held.root() / "R"), "found"));
}

TEST_CASE("an auxiliary document the find writes under a relative root loads when the document is in the working directory", "[urdf][load][yaml][find]")
{
    const include_tree::tree held;
    package_in(held);
    const std::filesystem::path document = beside_root_fixture::yaml_document(held, "auxiliary.xacro", "$(find p)/config/v.yaml");

    CHECK(loads_link(load_from(held, document, "R"), "found"));
}

#endif
