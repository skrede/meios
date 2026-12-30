#include "xacro_include_tree.h"
#include "silent_default_fixture.h"
#include "load_beside_root_fixture.h"

#include <meios/urdf.h>

#include <meios/io/source_stack.h>
#include <meios/io/bundle_source.h>
#include <meios/io/memory_source.h>
#include <meios/io/package_source.h>
#include <meios/io/resolved_asset.h>
#include <meios/io/directory_source.h>

#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/diagnostic_code.h>
#include <meios/diagnostic/capturing_log_sink.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <cstddef>
#include <utility>
#include <optional>
#include <filesystem>
#include <string_view>
#include <system_error>

using beside_root_fixture::load_outcome;
using beside_root_fixture::mesh_document;

namespace
{

const std::string solid         = "solid m\nendsolid m\n";
const std::string manifest_text = "<package format=\"3\"><name>p</name></package>";
const std::string required_text = include_tree::reads_leaf("package://p/part.xacro");
const std::string optional_text = include_tree::robot("<xacro:include filename=\"package://p/part.xacro\" optional=\"true\"/><link name=\"kept\"/>");

// Forwards to a directory layer and states no directory and no answers of its own, as a caller's own source may.
class forwarding
{
public:
    forwarding(const std::filesystem::path &root, meios::log_sink &log)
            : m_inner(root, log)
    {
    }

    static meios::capability_descriptor capabilities()
    {
        return meios::directory_source::capabilities();
    }

    std::optional<meios::resolved_asset> locate(std::string_view package, std::string_view relative)
    {
        return m_inner.locate(package, relative);
    }

    meios::source_lookup_result try_locate(std::string_view package, std::string_view relative)
    {
        return m_inner.try_locate(package, relative);
    }

    std::optional<std::filesystem::path> path_of(std::string_view package, std::string_view relative) const
    {
        return m_inner.path_of(package, relative);
    }

private:
    meios::directory_source m_inner;
};

// Every layout's outside/p exists, so a link to it finds the package's directory and nothing in it.
bool directory_link(const include_tree::tree &held, const std::string &target, const std::string &link)
{
    std::filesystem::create_directories(held.root() / "outside" / "p");
    std::filesystem::create_directories((held.root() / link).parent_path());
    std::error_code error;
    std::filesystem::create_directory_symlink(held.root() / target, held.root() / link, error);
    return !error;
}

std::filesystem::path lower_package(const include_tree::tree &held)
{
    held.write("r2/p/package.xml", manifest_text);
    held.write("r2/p/part.xacro", include_tree::binds("lower"));
    held.write("r2/p/c.yaml", "name: lower\n");
    return held.write("r2/p/meshes/m.stl", solid);
}

template<typename Layer = meios::directory_source>
load_outcome loaded(const include_tree::tree &held, const std::filesystem::path &document)
{
    meios::log_sink silent;
    meios::capturing_log_sink log{silent};
    meios::source_stack sources{Layer{held.root() / "r1", log}, Layer{held.root() / "r2", log}};
    return meios::load_urdf(document, meios::urdf_load_options{}, sources, log);
}

// Filenames are compared, since a temporary directory may be reached through a link.
template<typename Outcome>
bool refused_at(const Outcome &out, const std::filesystem::path &document)
{
    if(out.has_value())
        return false;
    UNSCOPED_INFO(out.error().message);
    return out.error().code == meios::diagnostic_code::uncontained_asset && out.error().loc.line == 1 && out.error().loc.file.filename() == document.filename();
}

}

TEST_CASE("a package include whose higher layer finds its package directory linked out of every root to an empty directory refuses as uncontained at its line through expand and load, "
          "optional or not, and no lower copy is read",
          "[urdf][xacro][include][load][containment][layer][link][refused_directory]")
{
    const include_tree::tree held;
    if(!directory_link(held, "outside/p", "r1/p"))
        SKIP("this host cannot create a symlink");
    lower_package(held);

    meios::log_sink log;
    meios::source_stack sources{meios::directory_source{held.root() / "r1", log}, meios::directory_source{held.root() / "r2", log}};
    for(const std::filesystem::path &document : {held.write("doc/required.xacro", required_text), held.write("doc/optional.xacro", optional_text)})
    {
        CHECK(refused_at(include_tree::expand_file(document, sources, log), document));
        CHECK(refused_at(loaded(held, document), document));
    }
}

TEST_CASE("a bundle layer that finds its package directory linked out of the bundle to an empty directory refuses a package include as uncontained at its line, and a package "
          "mesh missing there is a missing asset",
          "[urdf][xacro][include][load][containment][bundle][link][refused_directory]")
{
    const include_tree::tree held;
    if(!directory_link(held, "outside/p", "bm/p"))
        SKIP("this host cannot create a symlink");
    const std::filesystem::path required = held.write("doc/required.xacro", required_text);
    meios::log_sink silent;
    meios::capturing_log_sink log{silent};
    meios::source_stack sources{meios::bundle_source{held.root() / "bm", log}};
    meios::urdf_load_options warn;
    warn.on_missing = meios::missing_asset::warn;

    CHECK(refused_at(meios::load_urdf(required, meios::urdf_load_options{}, sources, log), required));
    const std::size_t mark    = log.size();
    const load_outcome missed = meios::load_urdf(mesh_document(held, "package://p/meshes/m.stl"), warn, sources, log);
    CHECK((missed && count_code(missed->diagnostics, meios::diagnostic_code::unresolved_asset) == 1));
    CHECK(count_code(log.records(mark), meios::diagnostic_code::uncontained_asset) == 0);
}

TEST_CASE("a caller's own typed layer ends a package lookup at its refusal of a file or of the package directory, and a mesh missing there is read from the lower layer",
          "[urdf][load][containment][layer][link][refused_directory]")
{
    const include_tree::tree file_out;
    file_out.write("outside/p/meshes/m.stl", solid);
    file_out.write("outside/p/c.yaml", "name: outside\n");
    if(!directory_link(file_out, "outside/p", "r1/p"))
        SKIP("this host cannot create a symlink");
    lower_package(file_out);
    const std::filesystem::path mesh = mesh_document(file_out, "package://p/meshes/m.stl");
    CHECK(refused_at(loaded<forwarding>(file_out, mesh), mesh));
#ifdef MEIOS_HAS_YAML
    const std::filesystem::path yaml = beside_root_fixture::yaml_document(file_out, "doc/yaml.xacro", "package://p/c.yaml");
    CHECK(refused_at(loaded<forwarding>(file_out, yaml), yaml));
#endif
    const include_tree::tree empty;
    REQUIRE(directory_link(empty, "outside/p", "r1/p"));
    const std::filesystem::path lower    = lower_package(empty);
    const std::filesystem::path required = empty.write("doc/required.xacro", required_text);
    CHECK(refused_at(loaded<forwarding>(empty, required), required));
    CHECK(beside_root_fixture::resolves_to(loaded<forwarding>(empty, mesh_document(empty, "package://p/meshes/m.stl")), lower));
}

TEST_CASE("a find-led include whose path-naming layer finds its package directory linked out of every root to an empty directory refuses as uncontained at its line, though a "
          "byte layer ranked below holds the file",
          "[urdf][xacro][include][containment][layer][memory][link][refused_directory]")
{
    const include_tree::tree held;
    if(!directory_link(held, "outside/p", "r1/p"))
        SKIP("this host cannot create a symlink");
    const std::filesystem::path document = held.write("doc/find.xacro", include_tree::reads_leaf("$(find p)/part.xacro"));
    meios::log_sink log;
    meios::memory_source below{log};
    below.add("p", "part.xacro", include_tree::binds("mem"));
    meios::source_stack sources{meios::directory_source{held.root() / "r1", log}, std::move(below)};

    CHECK(refused_at(include_tree::expand_file(document, sources, log), document));
}

TEST_CASE("a package directory link that names nothing is not found, so the next layer holding the package answers its include, its find-led include and its mesh",
          "[urdf][xacro][include][load][containment][layer][link][refused_directory]")
{
    const include_tree::tree held;
    if(!directory_link(held, "gone/p", "r1/p"))
        SKIP("this host cannot create a symlink");
    const std::filesystem::path lower = lower_package(held);

    CHECK(beside_root_fixture::loads_link(loaded(held, held.write("doc/package.xacro", required_text)), "lower"));
    CHECK(beside_root_fixture::loads_link(loaded(held, held.write("doc/find.xacro", include_tree::reads_leaf("$(find p)/part.xacro"))), "lower"));
    CHECK(beside_root_fixture::resolves_to(loaded(held, mesh_document(held, "package://p/meshes/m.stl")), lower));
}
