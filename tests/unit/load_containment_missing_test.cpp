#include "xacro_include_tree.h"
#include "silent_default_fixture.h"
#include "load_beside_root_fixture.h"

#include <meios/urdf.h>

#include <meios/io/source_stack.h>
#include <meios/io/directory_source.h>

#include <meios/bundle/result.h>
#include <meios/bundle/manifest.h>
#include <meios/bundle/package_writer.h>
#include <meios/bundle/scanner_registry.h>

#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/diagnostic_code.h>
#include <meios/diagnostic/capturing_log_sink.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <filesystem>
#include <system_error>

using beside_root_fixture::rooted;
using beside_root_fixture::resolves_to;
using beside_root_fixture::load_outcome;
using beside_root_fixture::mesh_document;

namespace
{

const std::string solid         = "solid m\nendsolid m\n";
const std::string manifest_text = "<package format=\"3\"><name>p</name></package>";

meios::urdf_load_options under(const include_tree::tree &held, meios::missing_asset on)
{
    meios::urdf_load_options opts = rooted(held);
    opts.on_missing          = on;
    return opts;
}

std::filesystem::path texture_document(const include_tree::tree &held, const std::string &filename)
{
    return held.write("doc/skin.xacro",
                      include_tree::robot("<link name=\"base\"><visual><geometry><box size=\"1 1 1\"/></geometry><material name=\"m\"><texture filename=\"" + filename +
                                          "\"/></material></visual></link>"));
}

// Filenames are compared, since a temporary directory may be reached through a link.
bool failed_at(const load_outcome &loaded, meios::diagnostic_code code, const std::filesystem::path &document)
{
    if(loaded)
        return false;
    UNSCOPED_INFO(loaded.error().message);
    return loaded.error().code == code && loaded.error().loc.line == 1 && loaded.error().loc.file.filename() == document.filename();
}

bool warned_missing(const load_outcome &loaded)
{
    return loaded && count_code(loaded->diagnostics, meios::diagnostic_code::unresolved_asset) == 1 && count_code(loaded->diagnostics, meios::diagnostic_code::uncontained_asset) == 0;
}

bool linked_out(const include_tree::tree &held, const std::string &target, const std::string &link)
{
    std::filesystem::create_directories(held.root() / target);
    std::filesystem::create_directories((held.root() / link).parent_path());
    std::error_code error;
    std::filesystem::create_directory_symlink(held.root() / target, held.root() / link, error);
    return !error;
}

meios::urdf_load_options two_roots(const include_tree::tree &held)
{
    meios::urdf_load_options opts;
    opts.package_roots = {held.root() / "r1", held.root() / "r2"};
    return opts;
}

}

TEST_CASE("a mesh climbing out of every root to nothing is a missing asset at its line, refused under fail and withdrawn under warn", "[urdf][load][mesh][containment][missing]")
{
    const include_tree::tree held;
    const std::filesystem::path document = mesh_document(held, "../nowhere/m.stl");

    CHECK(failed_at(meios::load_urdf(document, under(held, meios::missing_asset::fail)), meios::diagnostic_code::unresolved_asset, document));
    CHECK(warned_missing(meios::load_urdf(document, under(held, meios::missing_asset::warn))));
}

TEST_CASE("an absolute mesh, a file URI mesh and a climbing texture naming nothing outside every root are missing assets", "[urdf][load][mesh][texture][containment][missing]")
{
    const include_tree::tree held;
    const meios::urdf_load_options warn = under(held, meios::missing_asset::warn);

    CHECK(warned_missing(meios::load_urdf(mesh_document(held, (held.root() / "nowhere" / "a.stl").generic_string()), warn)));
    CHECK(warned_missing(meios::load_urdf(texture_document(held, "../nowhere/skin.png"), warn)));
    const std::filesystem::path document = mesh_document(held, "file://" + (held.root() / "nowhere" / "f.stl").generic_string());
    CHECK(warned_missing(meios::load_urdf(document, warn)));
    CHECK(failed_at(meios::load_urdf(document, under(held, meios::missing_asset::fail)), meios::diagnostic_code::unresolved_asset, document));
}

TEST_CASE("a mesh or a texture naming a file that exists outside every root refuses as uncontained under every asset policy, spelled relative, absolute or as a file URI",
          "[urdf][load][mesh][texture][containment][missing]")
{
    const include_tree::tree held;
    const std::filesystem::path mesh = held.write("outside/m.stl", solid);
    const std::filesystem::path skin = held.write("outside/skin.png", "png");

    for(const meios::missing_asset on : {meios::missing_asset::fail, meios::missing_asset::warn, meios::missing_asset::skip})
        for(const std::filesystem::path &document : {mesh_document(held, "../outside/m.stl"), mesh_document(held, "file://" + mesh.generic_string()),
                                                     texture_document(held, "../outside/skin.png"), texture_document(held, skin.generic_string())})
            CHECK(failed_at(meios::load_urdf(document, under(held, on)), meios::diagnostic_code::uncontained_asset, document));
}

TEST_CASE("a package mesh whose missing target leaves its package through a link out of every root is a missing asset with no unlocated record",
          "[urdf][load][mesh][containment][link][missing]")
{
    const include_tree::tree held;
    held.write("root/p/package.xml", manifest_text);
    if(!linked_out(held, "outside", "root/p/linked"))
        SKIP("this host cannot create a symlink");
    const std::filesystem::path document = mesh_document(held, "package://p/linked/m.stl");
    meios::log_sink silent;
    meios::capturing_log_sink log{silent};

    CHECK(failed_at(meios::load_urdf(document, under(held, meios::missing_asset::fail), log), meios::diagnostic_code::unresolved_asset, document));
    CHECK(count_code(log.records(), meios::diagnostic_code::uncontained_asset) == 0);
    CHECK(warned_missing(meios::load_urdf(document, under(held, meios::missing_asset::warn))));
}

TEST_CASE("an optional package include whose missing target leaves its package through a link out of every root is skipped", "[urdf][xacro][include][containment][link][missing]")
{
    const include_tree::tree held;
    held.write("root/p/package.xml", manifest_text);
    if(!linked_out(held, "outside", "root/p/linked"))
        SKIP("this host cannot create a symlink");
    const std::filesystem::path optional =
            held.write("doc/optional.xacro", include_tree::robot("<xacro:include filename=\"package://p/linked/missing.xacro\" optional=\"true\"/><link name=\"kept\"/>"));
    const std::filesystem::path required = held.write("doc/required.xacro", include_tree::reads_leaf("package://p/linked/missing.xacro"));

    const load_outcome skipped = meios::load_urdf(optional, rooted(held));
    CHECK(beside_root_fixture::loads_link(skipped, "kept"));
    CHECK((skipped && count_code(skipped->diagnostics, meios::diagnostic_code::unresolved_include) == 0));
    CHECK(failed_at(meios::load_urdf(required, rooted(held)), meios::diagnostic_code::unresolved_include, required));
}

TEST_CASE("a package mesh missing under a package directory a higher root finds linked out of every root is read from a lower root that holds it",
          "[urdf][load][mesh][containment][link][missing]")
{
    const include_tree::tree held;
    held.write("r2/p/package.xml", manifest_text);
    const std::filesystem::path lower = held.write("r2/p/meshes/m.stl", solid);
    if(!linked_out(held, "outside/p", "r1/p"))
        SKIP("this host cannot create a symlink");

    CHECK(resolves_to(meios::load_urdf(mesh_document(held, "package://p/meshes/m.stl"), two_roots(held)), lower));
}

#ifdef MEIOS_HAS_YAML

TEST_CASE("an auxiliary document naming nothing out of every root is a missing resource, and one missing under a package directory a higher root finds linked out of every root is "
          "read from a lower root",
          "[urdf][load][yaml][containment][link][missing]")
{
    const include_tree::tree held;
    const std::filesystem::path climb    = beside_root_fixture::yaml_document(held, "doc/climb.xacro", "../nowhere/missing.yaml");
    const std::filesystem::path absolute = beside_root_fixture::yaml_document(held, "doc/absolute.xacro", (held.root() / "nowhere" / "missing.yaml").generic_string());
    CHECK(failed_at(meios::load_urdf(climb, rooted(held)), meios::diagnostic_code::unresolved_asset, climb));
    CHECK(failed_at(meios::load_urdf(absolute, rooted(held)), meios::diagnostic_code::unresolved_asset, absolute));

    held.write("r2/p/package.xml", manifest_text);
    held.write("r2/p/cfg.yaml", "name: lower\n");
    if(!linked_out(held, "outside/p", "r1/p"))
        SKIP("this host cannot create a symlink");
    const std::filesystem::path document = beside_root_fixture::yaml_document(held, "doc/package.xacro", "package://p/cfg.yaml");
    CHECK(beside_root_fixture::loads_link(meios::load_urdf(document, two_roots(held)), "lower"));
}

#endif

TEST_CASE("the folder writer lists a mesh a warned load found nothing at outside every root as unresolved and copies nothing for it", "[urdf][load][mesh][bundle][containment][missing]")
{
    const include_tree::tree held;
    const load_outcome loaded = meios::load_urdf(mesh_document(held, "../nowhere/m.stl"), under(held, meios::missing_asset::warn));
    REQUIRE(loaded.has_value());
    std::filesystem::create_directories(held.root() / "root");
    meios::log_sink silent;
    meios::source_stack sources{meios::directory_source{held.root() / "root", silent}};
    meios::scanner_registry registry;
    meios::emit_result out{meios::emit_status::ok, 0, 0};

    const meios::asset_manifest manifest =
            meios::bundle_to_folder(loaded->robot, sources, registry, meios::folder_request{held.root() / "out", "rob", meios::collision_options{false}, true}, out, silent);
    CHECK(out.status == meios::emit_status::ok);
    CHECK(out.unresolved == 1);
    CHECK(manifest.entries.empty());
    CHECK(manifest.unresolved.size() == 1);
}
