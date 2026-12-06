#include "xacro_include_tree.h"
#include "load_beside_root_fixture.h"

#include <meios/ros/ros_package_source.h>

#include <meios/urdf.h>

#include <meios/io/source_stack.h>

#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/diagnostic_code.h>
#include <meios/diagnostic/capturing_log_sink.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <cstdint>
#include <filesystem>

using beside_root_fixture::load_outcome;

namespace
{

load_outcome load_from_prefix(const std::filesystem::path &document, const std::filesystem::path &prefix, meios::link_policy links)
{
    meios::log_sink silent;
    meios::capturing_log_sink log{silent};
    meios::source_stack sources{meios::ros_package_source({}, {prefix}, log)};
    meios::load_options options;
    options.includes.outside_links = links;
    return meios::load(document, options, sources, log);
}

const load_outcome &shown(const load_outcome &loaded)
{
    if(!loaded)
        UNSCOPED_INFO(static_cast<std::int32_t>(loaded.error().code) << ": " << loaded.error().message);
    return loaded;
}

bool refuses(const load_outcome &loaded, meios::diagnostic_code code)
{
    return !shown(loaded) && loaded.error().code == code;
}

std::filesystem::path ament_prefix(const include_tree::tree &held)
{
    held.write("pre/share/ament_index/resource_index/packages/p", "");
    held.write("pre/share/p/package.xml", "<package><name>p</name></package>");
    return held.root() / "pre";
}

}

TEST_CASE("an auxiliary document and a mesh spelled through a link directly in an ament prefix's share directory are followed only when outside links are followed",
          "[ros][load][layer][link]")
{
    const include_tree::tree held;
    const std::filesystem::path prefix = ament_prefix(held);
    const std::filesystem::path share  = prefix / "share";
    const std::filesystem::path mesh   = held.write("elsewhere/z.stl", "solid z\nendsolid z\n");
    if(!include_tree::linked(mesh, share / "linked.stl") || !include_tree::linked(held.write("elsewhere/z.yaml", "name: elsewhere\n"), share / "linked.yaml"))
    {
        SUCCEED("this host cannot create a symlink");
        return;
    }
    for(const std::string &filename : {(share / "linked.stl").generic_string(), std::string("$(find p)/../linked.stl")})
    {
        INFO(filename);
        const std::filesystem::path document = beside_root_fixture::mesh_document(held, filename);
        CHECK(refuses(load_from_prefix(document, prefix, meios::link_policy::contained), meios::diagnostic_code::uncontained_asset));
        CHECK(beside_root_fixture::resolves_to(shown(load_from_prefix(document, prefix, meios::link_policy::any)), mesh));
    }
#ifdef MEIOS_HAS_YAML
    for(const std::string &spec : {(share / "linked.yaml").generic_string(), std::string("$(find p)/../linked.yaml")})
    {
        INFO(spec);
        const std::filesystem::path document = beside_root_fixture::yaml_document(held, "doc/robot.xacro", spec);
        CHECK(refuses(load_from_prefix(document, prefix, meios::link_policy::contained), meios::diagnostic_code::unresolved_asset));
        CHECK(beside_root_fixture::loads_link(shown(load_from_prefix(document, prefix, meios::link_policy::any)), "elsewhere"));
    }
#endif
}
