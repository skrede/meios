#include "xacro_include_tree.h"
#include "load_beside_root_fixture.h"

#include <meios/urdf.h>

#include <meios/io/source_stack.h>
#include <meios/io/directory_source.h>

#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/completeness.h>
#include <meios/diagnostic/diagnostic_code.h>
#include <meios/diagnostic/capturing_log_sink.h>
#include <meios/diagnostic/captured_diagnostic.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <sstream>
#include <utility>
#include <algorithm>
#include <filesystem>

using beside_root_fixture::resolves_to;
using beside_root_fixture::load_outcome;

namespace
{

struct attempt
{
    load_outcome loaded;
    std::string log;
};

// The higher layer's file is a link to itself, which no lookup can follow; the lower layer holds a real one.
bool looped(const include_tree::tree &held, const std::string &relative, const std::string &lower)
{
    held.write("low/p/" + relative, lower);
    const std::filesystem::path link = held.root() / "high" / "p" / relative;
    std::filesystem::create_directories(link.parent_path());
    return include_tree::linked(link, link);
}

attempt load_layered(const include_tree::tree &held, const std::filesystem::path &document)
{
    std::ostringstream written;
    meios::log_sink_s inner{written};
    meios::capturing_log_sink log{inner};
    meios::source_stack sources{meios::directory_source{held.root() / "high", log}, meios::directory_source{held.root() / "low", log}};
    load_outcome loaded = meios::load_urdf(document, meios::urdf_load_options{}, sources, log);
    return {std::move(loaded), written.str()};
}

std::filesystem::path mesh_on_third_line(const include_tree::tree &held, const std::string &uri)
{
    return held.write("doc/robot.urdf", "<robot name=\"r\">\n<link name=\"base\">\n<visual><geometry><mesh filename=\"" + uri + "\"/></geometry></visual>\n</link></robot>");
}

bool one_warning(const attempt &made)
{
    return std::ranges::count(made.log, '\n') == 1 && made.log.find("[warn] (unresolved_asset) ") != std::string::npos;
}

void names_the_loop(const meios::captured_diagnostic &record, const std::filesystem::path &document, const std::string &path)
{
    INFO(record.message);
    CHECK(record.code == meios::diagnostic_code::unresolved_asset);
    CHECK(record.loc.file == document);
    REQUIRE(record.cause.has_value());
    CHECK(record.cause->native.value() != 0);
    CHECK(record.message.find("layer 0") != std::string::npos);
    CHECK(record.message.find(path) != std::string::npos);
    CHECK(record.message.find(meios::to_string(record.cause->operation)) != std::string::npos);
}

}

TEST_CASE("a mesh a higher layer fails on loads from the lower layer and one located warning names the failure", "[urdf][load][mesh][source][link]")
{
    const include_tree::tree held;
    if(!looped(held, "meshes/m.stl", "solid m\nendsolid m\n"))
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }
    const std::filesystem::path document = mesh_on_third_line(held, "package://p/meshes/m.stl");
    const attempt package                = load_layered(held, document);

    REQUIRE(resolves_to(package.loaded, held.root() / "low" / "p" / "meshes" / "m.stl"));
    REQUIRE(one_warning(package));
    REQUIRE(package.loaded->diagnostics.size() == 1);
    names_the_loop(package.loaded->diagnostics.front(), document, "p/meshes/m.stl");
    CHECK(package.loaded->diagnostics.front().loc.line == 3);
    CHECK(package.loaded->claims == (meios::all_claims & ~meios::completeness::deployment_complete));

    const attempt model = load_layered(held, mesh_on_third_line(held, "model://p/meshes/m.stl"));
    CHECK(resolves_to(model.loaded, held.root() / "low" / "p" / "meshes" / "m.stl"));
    CHECK(model.log == package.log);
}

TEST_CASE("an include a higher layer fails on refuses the load although the lower layer holds the file", "[urdf][load][include][source][link]")
{
    const include_tree::tree held;
    if(!looped(held, "urdf/x.xacro", include_tree::binds("lower")))
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }
    const attempt made = load_layered(held, held.write("doc/robot.xacro", include_tree::reads_leaf("package://p/urdf/x.xacro")));

    INFO(made.log);
    REQUIRE_FALSE(made.loaded.has_value());
    CHECK(made.loaded.error().code == meios::diagnostic_code::uncontained_asset);
    CHECK(made.log.find("passed over") == std::string::npos);
}

#ifdef MEIOS_HAS_YAML

TEST_CASE("an auxiliary document a higher layer fails on is read from the lower layer, with a warning at the document", "[urdf][load][yaml][source][link]")
{
    const include_tree::tree held;
    if(!looped(held, "v.yaml", "name: lower\n"))
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }
    const std::filesystem::path document = beside_root_fixture::yaml_document(held, "doc/robot.xacro", "package://p/v.yaml");
    const attempt made                   = load_layered(held, document);

    REQUIRE(beside_root_fixture::loads_link(made.loaded, "lower"));
    REQUIRE(one_warning(made));
    names_the_loop(made.loaded->diagnostics.front(), document, "p/v.yaml");
}

#endif
