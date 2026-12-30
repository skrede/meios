#include "xacro_include_tree.h"
#include "load_beside_root_fixture.h"

#include <meios/urdf.h>

#include <meios/io/source_stack.h>
#include <meios/io/directory_source.h>

#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/diagnostic_code.h>
#include <meios/diagnostic/capturing_log_sink.h>

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <filesystem>

using beside_root_fixture::load_outcome;
using beside_root_fixture::resolves_to;
using beside_root_fixture::mesh_document;

namespace
{

load_outcome load_under(const include_tree::tree &held, const std::filesystem::path &document, const std::filesystem::path &root)
{
    const include_tree::working_directory here(held.root());
    meios::log_sink silent;
    meios::capturing_log_sink log{silent};
    meios::source_stack sources{meios::directory_source{root, log}};
    return meios::load_urdf(document, meios::urdf_load_options{}, sources, log);
}

load_outcome load_rooted(const include_tree::tree &held, const std::filesystem::path &document, const std::filesystem::path &root)
{
    const include_tree::working_directory here(held.root());
    meios::urdf_load_options opts;
    opts.package_roots = {root};
    return meios::load_urdf(document, opts);
}

bool refused_with(const load_outcome &loaded, meios::diagnostic_code code)
{
    if(loaded.has_value())
        return false;
    UNSCOPED_INFO(static_cast<std::int32_t>(loaded.error().code) << ": " << loaded.error().message);
    return loaded.error().code == code;
}

void require_refused(const include_tree::tree &held, const char *root)
{
    CHECK(refused_with(load_under(held, mesh_document(held, "./q/meshes/a.stl"), root), meios::diagnostic_code::unresolved_asset));
    CHECK(refused_with(load_rooted(held, mesh_document(held, "./q/meshes/a.stl"), root), meios::diagnostic_code::unresolved_asset));
}

}

TEST_CASE("a relative mesh text written with a leading dot is led by a root spelled as the working directory where it names a package directory holding a manifest.xml",
          "[urdf][load][mesh][layer]")
{
    const include_tree::tree held;
    const std::filesystem::path mesh = held.write("q/meshes/a.stl", "solid q\nendsolid q\n");
    for(const char *root : {".", "./"})
    {
        INFO("root " << root);
        require_refused(held, root);
    }
    held.write("q/manifest.xml", "<package><name>q</name></package>");
    for(const char *root : {".", "./"})
    {
        INFO("root " << root);
        CHECK(resolves_to(load_under(held, mesh_document(held, "./q/meshes/a.stl"), root), mesh));
        CHECK(resolves_to(load_rooted(held, mesh_document(held, "./q/meshes/a.stl"), root), mesh));
    }
}

TEST_CASE("a manifest.xml that is a directory leads nothing", "[urdf][load][mesh][layer]")
{
    const include_tree::tree held;
    held.write("q/meshes/a.stl", "solid q\nendsolid q\n");
    std::filesystem::create_directories(held.root() / "q" / "manifest.xml");
    for(const char *root : {".", "./"})
    {
        INFO("root " << root);
        require_refused(held, root);
    }
}
