#include "xacro_include_tree.h"
#include "load_beside_root_fixture.h"

#include <meios/urdf.h>

#include <meios/io/source_stack.h>
#include <meios/io/directory_source.h>

#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/diagnostic_code.h>
#include <meios/diagnostic/capturing_log_sink.h>
#include <meios/diagnostic/captured_diagnostic.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <algorithm>
#include <filesystem>

using beside_root_fixture::resolves_to;
using beside_root_fixture::load_outcome;
using beside_root_fixture::mesh_document;

namespace
{

const std::string solid = "solid m\nendsolid m\n";

// The higher layer's p/<name> links out of every root; the lower layer holds a real file of the same name.
bool layered(const include_tree::tree &held, const std::string &name, const std::string &outside, const std::string &lower)
{
    std::filesystem::create_directories(held.root() / "r1" / "p");
    held.write("r2/p/" + name, lower);
    return include_tree::linked(held.write("outside/" + name, outside), held.root() / "r1" / "p" / name);
}

load_outcome load_layered(const include_tree::tree &held, const std::filesystem::path &document)
{
    meios::log_sink silent;
    meios::capturing_log_sink log{silent};
    meios::source_stack sources{meios::directory_source{held.root() / "r1", log}, meios::directory_source{held.root() / "r2", log}};
    return meios::load(document, meios::load_options{}, sources, log);
}

bool refused_at(const load_outcome &loaded, const std::filesystem::path &document)
{
    if(loaded)
        return false;
    UNSCOPED_INFO(loaded.error().message);
    return loaded.error().code == meios::diagnostic_code::uncontained_asset && loaded.error().loc.line == 1 && loaded.error().loc.file.filename() == document.filename();
}

bool unlocated_refusal(const load_outcome &loaded)
{
    return !loaded &&
            std::ranges::any_of(loaded.error().diagnostics,
                                [](const meios::captured_diagnostic &record) { return record.code == meios::diagnostic_code::uncontained_asset && record.loc.line == 0; });
}

}

TEST_CASE("a package mesh its answering layer refuses as uncontained refuses at its line, and no lower layer's copy is read", "[urdf][load][mesh][containment][layer][link]")
{
    const include_tree::tree held;
    if(!layered(held, "m.stl", solid, solid))
        SKIP("this host cannot create a symlink");
    const std::filesystem::path document = mesh_document(held, "package://p/m.stl");

    const load_outcome loaded = load_layered(held, document);
    CHECK_FALSE(resolves_to(loaded, held.root() / "r2" / "p" / "m.stl"));
    CHECK(refused_at(loaded, document));
    CHECK_FALSE(unlocated_refusal(loaded));
}

#ifdef MEIOS_HAS_YAML

using beside_root_fixture::loads_link;
using beside_root_fixture::yaml_document;

TEST_CASE("a package auxiliary document its answering layer refuses as uncontained refuses at its line, and no lower layer's copy is read",
          "[urdf][load][yaml][containment][layer][link]")
{
    const include_tree::tree held;
    if(!layered(held, "cfg.yaml", "name: outside\n", "name: lower\n"))
        SKIP("this host cannot create a symlink");
    const std::filesystem::path document = yaml_document(held, "doc/robot.xacro", "package://p/cfg.yaml");

    const load_outcome loaded = load_layered(held, document);
    CHECK_FALSE(loads_link(loaded, "lower"));
    CHECK(refused_at(loaded, document));
}

#endif
