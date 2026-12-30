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
#include <system_error>

using beside_root_fixture::loads_link;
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
    return meios::load_urdf(document, meios::urdf_load_options{}, sources, log);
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

bool include_layered(const include_tree::tree &held)
{
    return layered(held, "part.xacro", include_tree::binds("outside"), include_tree::binds("lower"));
}

include_tree::expansion_result expand_layered(const include_tree::tree &held, const std::string &text, const std::filesystem::path &document)
{
    meios::log_sink log;
    meios::source_stack sources{meios::directory_source{held.root() / "r1", log}, meios::directory_source{held.root() / "r2", log}};
    return include_tree::expand_text(text, document, sources, log);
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

TEST_CASE("a package include its answering layer refuses as uncontained refuses at its line through expand, and no lower layer's copy is read",
          "[urdf][xacro][include][load][containment][layer][link]")
{
    const include_tree::tree held;
    if(!include_layered(held))
        SKIP("this host cannot create a symlink");
    const std::string text                   = include_tree::reads_leaf("package://p/part.xacro");
    const include_tree::expansion_result out = expand_layered(held, text, held.write("doc/top.xacro", text));

    CHECK_FALSE(include_tree::renders_link(out, "lower"));
    REQUIRE_FALSE(out.has_value());
    UNSCOPED_INFO(out.error().message);
    CHECK(out.error().code == meios::diagnostic_code::uncontained_asset);
    CHECK(out.error().loc.line == 1);
    CHECK(out.error().loc.file.filename() == "top.xacro");
}

TEST_CASE("a package include its answering layer refuses as uncontained refuses at its line through load", "[urdf][xacro][include][load][containment][layer][link]")
{
    const include_tree::tree held;
    if(!include_layered(held))
        SKIP("this host cannot create a symlink");
    const std::filesystem::path document = held.write("doc/top.xacro", include_tree::reads_leaf("package://p/part.xacro"));

    const load_outcome loaded = load_layered(held, document);
    CHECK_FALSE(loads_link(loaded, "lower"));
    CHECK(refused_at(loaded, document));
}

// Outside an include a find asks the logging lookup rather than the include's quiet walk over the layers.
TEST_CASE("a find outside an include ends at its answering layer's containment refusal, and no lower layer's directory is named", "[urdf][xacro][find][containment][layer][link]")
{
    const include_tree::tree held;
    std::filesystem::create_directories(held.root() / "outside" / "p");
    std::filesystem::create_directories(held.root() / "r1");
    std::filesystem::create_directories(held.root() / "r2" / "p");
    std::error_code error;
    std::filesystem::create_directory_symlink(held.root() / "outside" / "p", held.root() / "r1" / "p", error);
    if(error)
        SKIP("this host cannot create a symlink");
    const std::string text = include_tree::robot("<link name=\"$(find p)\"/>");

    const include_tree::expansion_result out = expand_layered(held, text, held.write("doc/top.xacro", text));
    REQUIRE_FALSE(out.has_value());
    UNSCOPED_INFO(out.error().message);
    CHECK(out.error().code == meios::diagnostic_code::unresolved_find);
    CHECK(out.error().loc.line == 1);
}

#ifdef MEIOS_HAS_YAML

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
