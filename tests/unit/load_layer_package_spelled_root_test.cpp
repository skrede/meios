#include "xacro_include_tree.h"
#include "load_beside_root_fixture.h"

#include <meios/urdf.h>

#include <meios/io/source_stack.h>
#include <meios/io/directory_source.h>

#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/diagnostic_code.h>
#include <meios/diagnostic/capturing_log_sink.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <cstdint>
#include <filesystem>

using beside_root_fixture::loads_link;
using beside_root_fixture::load_outcome;
using beside_root_fixture::resolves_to;
using beside_root_fixture::mesh_document;

namespace
{

std::filesystem::path spelled_workspace(const include_tree::tree &held)
{
    held.write("ws/p/urdf/c.xacro", include_tree::robot("<link name=\"from_c\"/>"));
    held.write("ws/p/config/v.yaml", "name: y_v\n");
    return held.write("ws/p/meshes/a.stl", "solid a\nendsolid a\n");
}

load_outcome load_under(const include_tree::tree &held, const std::filesystem::path &document, const std::filesystem::path &root)
{
    const include_tree::working_directory here(held.root());
    meios::log_sink silent;
    meios::capturing_log_sink log{silent};
    meios::source_stack sources{meios::directory_source{root, log}};
    return meios::load(document, meios::load_options{}, sources, log);
}

load_outcome load_rooted(const include_tree::tree &held, const std::filesystem::path &document, const std::filesystem::path &root)
{
    const include_tree::working_directory here(held.root());
    meios::load_options opts;
    opts.package_roots = {root};
    return meios::load(document, opts);
}

std::filesystem::path dotted_package(const include_tree::tree &held)
{
    held.write("p/package.xml", "<package><name>p</name></package>");
    held.write("p/urdf/c.xacro", include_tree::robot("<link name=\"from_c\"/>"));
    held.write("p/urdf/include.xacro", include_tree::robot("<xacro:include filename=\"$(find p)/urdf/c.xacro\"/>"));
    held.write("p/urdf/robot.xacro", include_tree::robot("<link name=\"base\"><visual><geometry><mesh filename=\"$(find p)/meshes/a.stl\"/></geometry></visual></link>"));
    return held.write("p/meshes/a.stl", "solid a\nendsolid a\n");
}

bool refused_with(const load_outcome &loaded, meios::diagnostic_code code)
{
    if(loaded.has_value())
        return false;
    UNSCOPED_INFO(static_cast<std::int32_t>(loaded.error().code) << ": " << loaded.error().message);
    return loaded.error().code == code;
}

bool lists_document_and_roots_only(const load_outcome &loaded)
{
    if(loaded.has_value())
        return false;
    const std::string &message = loaded.error().message;
    UNSCOPED_INFO(message);
    return message.find("lands outside every directory that admits it") != std::string::npos && message.find("each configured package root") != std::string::npos &&
            message.find("source layer") == std::string::npos;
}

}

TEST_CASE("a find-led mesh through a directory layer configured with a relative or dotted root resolves the layer's file, as its include reads", "[urdf][load][mesh][layer]")
{
    const include_tree::tree held;
    const std::filesystem::path mesh     = spelled_workspace(held);
    const std::filesystem::path meshed   = mesh_document(held, "$(find p)/meshes/a.stl");
    const std::filesystem::path included = held.write("doc/include.xacro", include_tree::robot("<xacro:include filename=\"$(find p)/urdf/c.xacro\"/>"));

    for(const char *root : {"ws", "./ws", "./ws/../ws"})
    {
        INFO("root " << root);
        CHECK(resolves_to(load_under(held, meshed, root), mesh));
        CHECK(loads_link(load_under(held, included, root), "from_c"));
    }
    const load_outcome unled = load_under(held, mesh_document(held, "../ws/p/meshes/a.stl"), "ws");
    CHECK(refused_with(unled, meios::diagnostic_code::uncontained_asset));
    CHECK(lists_document_and_roots_only(unled));
}

TEST_CASE("a find-led mesh through a directory layer or a package root spelled as the working directory resolves the file its include reads, "
          "and a copy beside the document is read first",
          "[urdf][load][mesh][layer]")
{
    const include_tree::tree held;
    const std::filesystem::path mesh = dotted_package(held);
    for(const char *root : {".", "./"})
    {
        INFO("root " << root);
        CHECK(resolves_to(load_under(held, "p/urdf/robot.xacro", root), mesh));
        CHECK(resolves_to(load_rooted(held, "p/urdf/robot.xacro", root), mesh));
        CHECK(loads_link(load_under(held, "p/urdf/include.xacro", root), "from_c"));
    }
    const std::filesystem::path beside = held.write("p/urdf/p/meshes/a.stl", "solid b\nendsolid b\n");
    for(const char *root : {".", "./"})
    {
        INFO("root " << root);
        CHECK(resolves_to(load_under(held, "p/urdf/robot.xacro", root), beside));
        CHECK(resolves_to(load_rooted(held, "p/urdf/robot.xacro", root), beside));
    }
}

TEST_CASE("a relative mesh text without a leading dot is not led by a root spelled as the working directory", "[urdf][load][mesh][layer]")
{
    const include_tree::tree held;
    held.write("q/meshes/a.stl", "solid q\nendsolid q\n");
    held.write("meshes/a.stl", "solid m\nendsolid m\n");
    CHECK(refused_with(load_under(held, mesh_document(held, "../q/meshes/a.stl"), "."), meios::diagnostic_code::uncontained_asset));
    CHECK(refused_with(load_under(held, mesh_document(held, "meshes/a.stl"), "."), meios::diagnostic_code::unresolved_asset));
}

TEST_CASE("a relative mesh text written with a leading dot is led by a root spelled as the working directory only where it names a package directory holding a manifest",
          "[urdf][load][mesh][layer]")
{
    const include_tree::tree held;
    held.write("meshes/a.stl", "solid m\nendsolid m\n");
    const std::filesystem::path mesh = held.write("q/meshes/a.stl", "solid q\nendsolid q\n");
    for(const char *root : {".", "./"})
    {
        INFO("root " << root);
        CHECK(refused_with(load_under(held, mesh_document(held, "./meshes/a.stl"), root), meios::diagnostic_code::unresolved_asset));
        CHECK(refused_with(load_rooted(held, mesh_document(held, "./meshes/a.stl"), root), meios::diagnostic_code::unresolved_asset));
        CHECK(refused_with(load_under(held, mesh_document(held, "./q/meshes/a.stl"), root), meios::diagnostic_code::unresolved_asset));
        CHECK(refused_with(load_rooted(held, mesh_document(held, "./q/meshes/a.stl"), root), meios::diagnostic_code::unresolved_asset));
    }
    held.write("q/package.xml", "<package><name>q</name></package>");
    for(const char *root : {".", "./"})
    {
        INFO("root " << root);
        CHECK(resolves_to(load_under(held, mesh_document(held, "./q/meshes/a.stl"), root), mesh));
        CHECK(resolves_to(load_rooted(held, mesh_document(held, "./q/meshes/a.stl"), root), mesh));
    }
}

#ifdef MEIOS_HAS_YAML

TEST_CASE("a find-led auxiliary document through a directory layer configured with a relative root is looked for beside the document that reads it only, "
          "and reads through an absolute root",
          "[urdf][load][yaml][layer]")
{
    const include_tree::tree held;
    spelled_workspace(held);
    const std::filesystem::path document = beside_root_fixture::yaml_document(held, "doc/auxiliary.xacro", "$(find p)/config/v.yaml");

    CHECK(refused_with(load_under(held, document, "ws"), meios::diagnostic_code::unresolved_asset));
    CHECK(refused_with(load_under(held, document, "./ws"), meios::diagnostic_code::unresolved_asset));
    CHECK(loads_link(load_under(held, document, held.root() / "ws"), "y_v"));
    CHECK(loads_link(load_under(held, document, held.root() / "." / "ws"), "y_v"));
}

TEST_CASE("a find-led auxiliary document through a directory layer or a package root spelled as the working directory is looked for beside "
          "the document that reads it only",
          "[urdf][load][yaml][layer]")
{
    const include_tree::tree held;
    dotted_package(held);
    held.write("p/config/v.yaml", "name: y_v\n");
    beside_root_fixture::yaml_document(held, "p/urdf/auxiliary.xacro", "$(find p)/config/v.yaml");
    for(const char *root : {".", "./"})
    {
        INFO("root " << root);
        CHECK(refused_with(load_under(held, "p/urdf/auxiliary.xacro", root), meios::diagnostic_code::unresolved_asset));
        CHECK(refused_with(load_rooted(held, "p/urdf/auxiliary.xacro", root), meios::diagnostic_code::unresolved_asset));
    }
}

#endif
