#include "xacro_include_tree.h"
#include "silent_default_fixture.h"
#include "load_beside_root_fixture.h"

#include <meios/urdf.h>

#include <meios/diagnostic/diagnostic_code.h>
#include <meios/diagnostic/operation_failure.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <filesystem>
#include <system_error>

using beside_root_fixture::resolves_to;
using beside_root_fixture::load_outcome;
using beside_root_fixture::mesh_document;

namespace
{

const std::string solid = "solid m\nendsolid m\n";

// A directory link to itself no supported host can canonicalize; false when this host cannot make one or resolves the root anyway.
bool unresolvable(const include_tree::tree &held, const std::string &loop, const std::filesystem::path &root)
{
    std::filesystem::create_directories((held.root() / loop).parent_path());
    std::error_code error;
    std::filesystem::create_directory_symlink(held.root() / loop, held.root() / loop, error);
    if(error)
        return false;
    static_cast<void>(std::filesystem::weakly_canonical(root, error));
    return static_cast<bool>(error);
}

meios::urdf_load_options looped(const include_tree::tree &held, meios::missing_asset on = meios::missing_asset::fail)
{
    meios::urdf_load_options opts;
    opts.package_roots = {held.root() / "good", held.root() / "c" / "loop" / "pkgs"};
    opts.on_missing    = on;
    return opts;
}

meios::urdf_load_options rooted_at(const std::filesystem::path &root)
{
    meios::urdf_load_options opts;
    opts.package_roots = {root};
    return opts;
}

// Filenames are compared, since a temporary directory may be reached through a link.
bool failed_at(const load_outcome &loaded, meios::diagnostic_code code, const std::filesystem::path &document)
{
    if(loaded)
        return false;
    UNSCOPED_INFO(loaded.error().message);
    return loaded.error().code == code && loaded.error().loc.line == 1 && loaded.error().loc.file.filename() == document.filename();
}

bool refused_uncaused(const load_outcome &loaded, const std::filesystem::path &document)
{
    return failed_at(loaded, meios::diagnostic_code::uncontained_asset, document) && !loaded.error().cause;
}

bool reported_root(const load_outcome &loaded, const std::filesystem::path &document)
{
    return failed_at(loaded, meios::diagnostic_code::unresolved_asset, document) && loaded.error().cause && loaded.error().cause->operation == meios::operation_kind::canonicalize;
}

}

TEST_CASE("a mesh naming a file outside every root refuses as uncontained at its line beside a package root that cannot be resolved", "[urdf][load][mesh][containment][root_failure]")
{
    const include_tree::tree held;
    if(!unresolvable(held, "c/loop", held.root() / "c" / "loop" / "pkgs"))
        SKIP("this host cannot create a looping link, or resolves one");
    std::filesystem::create_directories(held.root() / "good");
    const std::filesystem::path document = mesh_document(held, held.write("outside/m.stl", solid).generic_string());

    CHECK(refused_uncaused(meios::load_urdf(document, looped(held)), document));
}

TEST_CASE("a mesh naming nothing outside every root is a missing asset under warn beside a package root that cannot be resolved", "[urdf][load][mesh][containment][root_failure]")
{
    const include_tree::tree held;
    if(!unresolvable(held, "c/loop", held.root() / "c" / "loop" / "pkgs"))
        SKIP("this host cannot create a looping link, or resolves one");
    std::filesystem::create_directories(held.root() / "good");
    const load_outcome loaded = meios::load_urdf(mesh_document(held, (held.root() / "outside" / "gone.stl").generic_string()), looped(held, meios::missing_asset::warn));

    REQUIRE(loaded.has_value());
    CHECK(count_code(loaded->diagnostics, meios::diagnostic_code::unresolved_asset) == 1);
    CHECK(count_code(loaded->diagnostics, meios::diagnostic_code::uncontained_asset) == 0);
}

TEST_CASE("a package mesh under a good root resolves beside a package root that cannot be resolved", "[urdf][load][mesh][containment][root_failure]")
{
    const include_tree::tree held;
    if(!unresolvable(held, "c/loop", held.root() / "c" / "loop" / "pkgs"))
        SKIP("this host cannot create a looping link, or resolves one");
    held.write("good/p/package.xml", "<package format=\"3\"><name>p</name></package>");
    const std::filesystem::path mesh = held.write("good/p/meshes/m.stl", solid);

    CHECK(resolves_to(meios::load_urdf(mesh_document(held, "package://p/meshes/m.stl"), looped(held)), mesh));
}

TEST_CASE("a package root that cannot be resolved is reported only for a mesh its spelling would hold", "[urdf][load][mesh][containment][link][root_failure]")
{
    const include_tree::tree held;
    const std::filesystem::path root = held.root() / "d" / "loop" / "..";
    if(!unresolvable(held, "d/loop", root))
        SKIP("this host cannot create a looping link, or resolves one");
    const std::filesystem::path under = mesh_document(held, held.write("d/m.stl", solid).generic_string());
    CHECK(reported_root(meios::load_urdf(under, rooted_at(root)), under));

    const std::filesystem::path outside = mesh_document(held, held.write("outside/m.stl", solid).generic_string());
    CHECK(refused_uncaused(meios::load_urdf(outside, rooted_at(root)), outside));

    std::error_code error;
    std::filesystem::create_directory_symlink(held.root(), held.root() / "alias", error);
    if(error)
        SKIP("this host cannot create a symlink");
    const std::filesystem::path aliased = mesh_document(held, (held.root() / "alias" / "d" / "m.stl").generic_string());
    CHECK(reported_root(meios::load_urdf(aliased, rooted_at(held.root() / "alias" / "d" / "loop" / "..")), aliased));
}

#ifdef MEIOS_HAS_YAML

TEST_CASE("an auxiliary document climbing to a file outside every root refuses as uncontained beside a package root that cannot be resolved",
          "[urdf][load][yaml][containment][root_failure]")
{
    const include_tree::tree held;
    if(!unresolvable(held, "c/loop", held.root() / "c" / "loop" / "pkgs"))
        SKIP("this host cannot create a looping link, or resolves one");
    std::filesystem::create_directories(held.root() / "good");
    held.write("outside/cfg.yaml", "name: outside\n");
    const std::filesystem::path document = beside_root_fixture::yaml_document(held, "doc/climb.xacro", "../outside/cfg.yaml");

    CHECK(failed_at(meios::load_urdf(document, looped(held)), meios::diagnostic_code::uncontained_asset, document));
}

#endif
