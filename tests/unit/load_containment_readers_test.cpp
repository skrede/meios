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
#include <filesystem>

using beside_root_fixture::rooted;
using beside_root_fixture::resolves_to;
using beside_root_fixture::load_outcome;
using beside_root_fixture::mesh_document;

namespace
{

const std::string solid = "solid m\nendsolid m\n";

// Filenames are compared, since a temporary directory may be reached through a link.
bool refused_uncontained(const load_outcome &loaded, const std::filesystem::path &document)
{
    if(loaded)
        return false;
    UNSCOPED_INFO(loaded.error().message);
    return loaded.error().code == meios::diagnostic_code::uncontained_asset && loaded.error().loc.line == 1 && loaded.error().loc.file.filename() == document.filename();
}

load_outcome load_in_layer(const std::filesystem::path &document, const std::filesystem::path &root)
{
    meios::log_sink silent;
    meios::capturing_log_sink log{silent};
    meios::source_stack sources{meios::directory_source{root, log}};
    return meios::load_urdf(document, meios::urdf_load_options{}, sources, log);
}

}

TEST_CASE("a mesh beside its document resolves, and an absolute mesh outside every root refuses as uncontained", "[urdf][load][mesh][containment]")
{
    const include_tree::tree held;
    const std::filesystem::path beside  = held.write("doc/m.stl", solid);
    const std::filesystem::path outside = held.write("outside/m.stl", solid);

    CHECK(resolves_to(meios::load_urdf(mesh_document(held, "m.stl"), rooted(held)), beside));
    const std::filesystem::path document = mesh_document(held, outside.generic_string());
    CHECK(refused_uncontained(meios::load_urdf(document, rooted(held)), document));
}

TEST_CASE("a mesh linked beside its document into a configured root resolves to its target", "[urdf][load][mesh][containment][link]")
{
    const include_tree::tree held;
    const std::filesystem::path target   = held.write("root/common/m.stl", solid);
    const std::filesystem::path document = mesh_document(held, "m.stl");
    if(!include_tree::linked(target, held.root() / "doc" / "m.stl"))
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }

    CHECK(resolves_to(meios::load_urdf(document, rooted(held)), target));
}

TEST_CASE("a mesh linked beside its document out of every root refuses as uncontained, and a configured root's copy of the same name is not read",
          "[urdf][load][mesh][containment][link]")
{
    const include_tree::tree held;
    const std::filesystem::path copy     = held.write("root/m.stl", solid);
    const std::filesystem::path document = mesh_document(held, "m.stl");
    if(!include_tree::linked(held.write("elsewhere/m.stl", solid), held.root() / "doc" / "m.stl"))
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }

    const load_outcome refused = meios::load_urdf(document, rooted(held));
    CHECK_FALSE(resolves_to(refused, copy));
    CHECK(refused_uncontained(refused, document));
}

TEST_CASE("a mesh whose leading .. lands under a configured root resolves, and one landing outside every root refuses as uncontained", "[urdf][load][mesh][containment]")
{
    const include_tree::tree held;
    const std::filesystem::path under = held.write("root/p/m.stl", solid);
    held.write("outside/m.stl", solid);

    CHECK(resolves_to(meios::load_urdf(mesh_document(held, "../root/p/m.stl"), rooted(held)), under));
    const std::filesystem::path document = mesh_document(held, "../outside/m.stl");
    CHECK(refused_uncontained(meios::load_urdf(document, rooted(held)), document));
}

TEST_CASE("a relative mesh landing under a directory layer's root resolves", "[urdf][load][mesh][containment][layer]")
{
    const include_tree::tree held;
    const std::filesystem::path under = held.write("ws/p/meshes/m.stl", solid);

    CHECK(resolves_to(load_in_layer(mesh_document(held, "../ws/p/meshes/m.stl"), held.root() / "ws"), under));
}

#ifdef MEIOS_HAS_YAML

using beside_root_fixture::loads_link;
using beside_root_fixture::yaml_document;

TEST_CASE("an auxiliary document beside its document loads, and an absolute one outside every root refuses as uncontained", "[urdf][load][yaml][containment]")
{
    const include_tree::tree held;
    held.write("doc/cfg.yaml", "name: beside\n");
    const std::filesystem::path outside = held.write("outside/cfg.yaml", "name: outside\n");

    CHECK(loads_link(meios::load_urdf(yaml_document(held, "doc/robot.xacro", "cfg.yaml"), rooted(held)), "beside"));
    const std::filesystem::path document = yaml_document(held, "doc/absolute.xacro", outside.generic_string());
    CHECK(refused_uncontained(meios::load_urdf(document, rooted(held)), document));
}

TEST_CASE("an auxiliary document linked beside its document into a configured root loads its target", "[urdf][load][yaml][containment][link]")
{
    const include_tree::tree held;
    const std::filesystem::path target   = held.write("root/common/cfg.yaml", "name: linked\n");
    const std::filesystem::path document = yaml_document(held, "doc/robot.xacro", "cfg.yaml");
    if(!include_tree::linked(target, held.root() / "doc" / "cfg.yaml"))
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }

    CHECK(loads_link(meios::load_urdf(document, rooted(held)), "linked"));
}

TEST_CASE("an auxiliary document linked beside its document out of every root refuses as uncontained, and a configured root's copy of the same name is not read",
          "[urdf][load][yaml][containment][link]")
{
    const include_tree::tree held;
    held.write("root/cfg.yaml", "name: copy\n");
    const std::filesystem::path document = yaml_document(held, "doc/robot.xacro", "cfg.yaml");
    if(!include_tree::linked(held.write("elsewhere/cfg.yaml", "name: elsewhere\n"), held.root() / "doc" / "cfg.yaml"))
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }

    const load_outcome refused = meios::load_urdf(document, rooted(held));
    CHECK_FALSE(loads_link(refused, "copy"));
    CHECK(refused_uncontained(refused, document));
}

TEST_CASE("an auxiliary document whose leading .. lands under a configured root or a directory layer's root loads, and one landing outside every root refuses as uncontained",
          "[urdf][load][yaml][containment][layer]")
{
    const include_tree::tree held;
    held.write("root/p/cfg.yaml", "name: rooted\n");
    held.write("ws/p/cfg.yaml", "name: layered\n");
    held.write("outside/cfg.yaml", "name: outside\n");

    CHECK(loads_link(meios::load_urdf(yaml_document(held, "doc/rooted.xacro", "../root/p/cfg.yaml"), rooted(held)), "rooted"));
    CHECK(loads_link(load_in_layer(yaml_document(held, "doc/layered.xacro", "../ws/p/cfg.yaml"), held.root() / "ws"), "layered"));
    const std::filesystem::path outside = yaml_document(held, "doc/outside.xacro", "../outside/cfg.yaml");
    CHECK(refused_uncontained(meios::load_urdf(outside, rooted(held)), outside));
}

TEST_CASE("an auxiliary document missing where its leading .. lands is a missing resource, under a configured root or outside every root", "[urdf][load][yaml][containment]")
{
    const include_tree::tree held;
    const std::filesystem::path rooted_miss = yaml_document(held, "doc/rooted.xacro", "../root/p/missing.yaml");
    const std::filesystem::path stray_miss  = yaml_document(held, "doc/stray.xacro", "../nowhere/missing.yaml");

    for(const std::filesystem::path &document : {rooted_miss, stray_miss})
    {
        const load_outcome missed = meios::load_urdf(document, rooted(held));
        REQUIRE_FALSE(missed.has_value());
        CHECK(missed.error().code == meios::diagnostic_code::unresolved_asset);
        CHECK(missed.error().loc.line == 1);
        CHECK(missed.error().loc.file.filename() == document.filename());
    }
}

#endif
