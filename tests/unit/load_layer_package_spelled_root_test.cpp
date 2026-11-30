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

#ifdef MEIOS_HAS_YAML

TEST_CASE("a find-led auxiliary document through a directory layer configured with a relative root is looked for beside the document that reads it only, "
          "and reads through an absolute root",
          "[urdf][load][yaml][layer]")
{
    const include_tree::tree held;
    spelled_workspace(held);
    const std::filesystem::path document = beside_root_fixture::yaml_document(held, "doc/aux.xacro", "$(find p)/config/v.yaml");

    CHECK(refused_with(load_under(held, document, "ws"), meios::diagnostic_code::unresolved_asset));
    CHECK(refused_with(load_under(held, document, "./ws"), meios::diagnostic_code::unresolved_asset));
    CHECK(loads_link(load_under(held, document, held.root() / "ws"), "y_v"));
    CHECK(loads_link(load_under(held, document, held.root() / "." / "ws"), "y_v"));
}

#endif
