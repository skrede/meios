#include "xacro_include_tree.h"
#include "load_beside_root_fixture.h"

#include <meios/urdf.h>

#include <meios/io/source_stack.h>
#include <meios/io/directory_source.h>

#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/missing_asset.h>
#include <meios/diagnostic/diagnostic_code.h>
#include <meios/diagnostic/capturing_log_sink.h>

#ifdef MEIOS_TEST_HAS_ROS_PACKAGE
    #include <meios/ros/ros_package_source.h>
#endif

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <sstream>
#include <utility>
#include <algorithm>
#include <filesystem>

using beside_root_fixture::rooted;
using beside_root_fixture::loads_link;
using beside_root_fixture::resolves_to;
using beside_root_fixture::load_outcome;

namespace
{

struct attempt
{
    load_outcome loaded;
    std::string log;
};

std::filesystem::path spelled_document(const include_tree::tree &held, const std::string &uri)
{
    return held.write("doc/robot.urdf", "<robot name=\"r\">\n<link name=\"base\">\n<visual><geometry><mesh filename=\"" + uri + "\"/></geometry></visual>\n</link></robot>");
}

attempt load_layered(const include_tree::tree &held, const std::string &uri, meios::missing_asset on_missing = meios::missing_asset::fail)
{
    std::ostringstream written;
    meios::log_sink_s inner{written};
    meios::capturing_log_sink log{inner};
    meios::source_stack sources{meios::directory_source{held.root() / "high", log}, meios::directory_source{held.root() / "low", log}};
    meios::urdf_load_options opts;
    opts.on_missing     = on_missing;
    load_outcome loaded = meios::load_urdf(spelled_document(held, uri), opts, sources, log);
    return {std::move(loaded), written.str()};
}

std::string named_as_package(std::string log)
{
    const std::string written = "model://";
    for(std::string::size_type at = log.find(written); at != std::string::npos; at = log.find(written, at))
        log.replace(at, written.size(), "package://");
    return log;
}

bool one_record(const std::string &log, const std::string &graded)
{
    return std::ranges::count(log, '\n') == 1 && log.find(graded) != std::string::npos;
}

void refuse_alike(const include_tree::tree &held, const std::string &rest, meios::diagnostic_code code)
{
    INFO(rest);
    const attempt model   = load_layered(held, "model://" + rest);
    const attempt package = load_layered(held, "package://" + rest);

    REQUIRE_FALSE(model.loaded.has_value());
    CHECK(model.loaded.error().code == code);
    CHECK(model.loaded.error().loc.line == 3);
    CHECK(one_record(model.log, "robot.urdf:3:"));
    CHECK(one_record(model.log, "[error] (" + std::string(meios::to_string(code)) + ") "));
    CHECK(model.log.find("model://") != std::string::npos);
    CHECK(model.log.find("package://") == std::string::npos);
    CHECK(named_as_package(model.log) == package.log);
}

}

TEST_CASE("a model reference takes the first layer's file and discloses the lower layer that also holds it, as a package reference does", "[urdf][load][mesh][source]")
{
    const include_tree::tree held;
    const std::filesystem::path mesh = held.write("high/p/meshes/a.stl", "solid high\nendsolid high\n");
    held.write("low/p/meshes/a.stl", "solid low\nendsolid low\n");

    const attempt model   = load_layered(held, "model://p/meshes/a.stl");
    const attempt package = load_layered(held, "package://p/meshes/a.stl");
    CHECK(resolves_to(model.loaded, mesh));
    CHECK(resolves_to(package.loaded, mesh));
    CHECK(one_record(model.log, "[info] "));
    CHECK(model.log == package.log);
}

TEST_CASE("a model reference is refused where its package spelling is, under the same code at the same line", "[urdf][load][mesh][source]")
{
    const include_tree::tree held;
    held.write("high/a.stl", "solid root\nendsolid root\n");
    held.write("high/p/a.stl", "solid a\nendsolid a\n");
    held.write("low/p/a.stl", "solid a\nendsolid a\n");

    for(const char *rest : {"", "p", "p/", "/a.stl", "p//a.stl", "./a.stl", "../a.stl", "a\\b/x.stl"})
        refuse_alike(held, rest, meios::diagnostic_code::malformed_asset_uri);
    refuse_alike(held, "absent/a.stl", meios::diagnostic_code::unresolved_asset);
    if(include_tree::linked(held.write("outside/m.stl", "solid m\nendsolid m\n"), held.root() / "high" / "p" / "m.stl"))
        refuse_alike(held, "p/m.stl", meios::diagnostic_code::uncontained_asset);
}

TEST_CASE("a model reference no source serves is graded by the missing-asset policy", "[urdf][load][mesh][source]")
{
    const include_tree::tree held;
    const attempt model   = load_layered(held, "model://absent/a.stl", meios::missing_asset::warn);
    const attempt package = load_layered(held, "package://absent/a.stl", meios::missing_asset::warn);

    REQUIRE(model.loaded.has_value());
    REQUIRE(package.loaded.has_value());
    CHECK(model.loaded->claims == package.loaded->claims);
    CHECK(one_record(model.log, "[warn] (unresolved_asset) "));
    CHECK(named_as_package(model.log) == package.log);
}

TEST_CASE("a model reference is taken byte for byte, never percent-decoded", "[urdf][load][mesh][source]")
{
    const include_tree::tree held;
    held.write("high/p/a b.stl", "solid decoded\nendsolid decoded\n");
    refuse_alike(held, "p/a%20b.stl", meios::diagnostic_code::unresolved_asset);

    const std::filesystem::path literal = held.write("high/p/a%20b.stl", "solid literal\nendsolid literal\n");
    CHECK(resolves_to(load_layered(held, "model://p/a%20b.stl").loaded, literal));
}

TEST_CASE("a model reference is not looked for in the working directory or beside the document", "[urdf][load][mesh][source]")
{
    const include_tree::tree held;
    held.write("here/p/a.stl", "solid here\nendsolid here\n");
    held.write("doc/p/a.stl", "solid beside\nendsolid beside\n");
    const include_tree::working_directory here(held.root() / "here");

    refuse_alike(held, "p/a.stl", meios::diagnostic_code::unresolved_asset);
}

#ifdef MEIOS_TEST_HAS_ROS_PACKAGE

TEST_CASE("a ROS layer answers a model reference by the name its manifest declares", "[urdf][load][mesh][source]")
{
    const include_tree::tree held;
    held.write("ws/folder/package.xml", "<package><name>declared</name></package>");
    const std::filesystem::path mesh = held.write("ws/folder/a.stl", "solid a\nendsolid a\n");
    meios::log_sink silent;
    meios::capturing_log_sink log{silent};
    meios::source_stack sources{meios::ros_package_source{{held.root() / "ws"}, {}, log}};

    CHECK(resolves_to(meios::load_urdf(spelled_document(held, "model://declared/a.stl"), {}, sources, log), mesh));
    CHECK_FALSE(meios::load_urdf(spelled_document(held, "model://folder/a.stl"), {}, sources, log).has_value());
}

#endif

TEST_CASE("an include refuses a model filename whose package spelling reads the file", "[urdf][load][include]")
{
    const include_tree::tree held;
    held.write("root/p/urdf/x.xacro", include_tree::binds("included"));

    CHECK(loads_link(meios::load_urdf(held.write("doc/package.xacro", include_tree::reads_leaf("package://p/urdf/x.xacro")), rooted(held)), "included"));
    const load_outcome refused = meios::load_urdf(held.write("doc/model.xacro", include_tree::reads_leaf("model://p/urdf/x.xacro")), rooted(held));
    REQUIRE_FALSE(refused.has_value());
    CHECK(refused.error().code == meios::diagnostic_code::unresolved_include);
}

#ifdef MEIOS_HAS_YAML

TEST_CASE("an auxiliary document refuses a model spec whose package spelling reads the file", "[urdf][load][yaml]")
{
    const include_tree::tree held;
    held.write("root/p/v.yaml", "name: read\n");

    CHECK(loads_link(meios::load_urdf(beside_root_fixture::yaml_document(held, "doc/package.xacro", "package://p/v.yaml"), rooted(held)), "read"));
    const load_outcome refused = meios::load_urdf(beside_root_fixture::yaml_document(held, "doc/model.xacro", "model://p/v.yaml"), rooted(held));
    REQUIRE_FALSE(refused.has_value());
    CHECK(refused.error().code == meios::diagnostic_code::unresolved_asset);
}

#endif
