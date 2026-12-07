#include "xacro_include_tree.h"
#include "ros_package_fixture.h"
#include "load_beside_root_fixture.h"

#include <meios/ros/ros_package_source.h>

#include <meios/urdf.h>

#include <meios/io/source_stack.h>

#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/diagnostic_code.h>
#include <meios/diagnostic/operation_failure.h>
#include <meios/diagnostic/capturing_log_sink.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <filesystem>
#include <string_view>
#include <system_error>

using beside_root_fixture::loads_link;
using beside_root_fixture::resolves_to;
using beside_root_fixture::mesh_document;

namespace
{

const std::string solid    = "solid m\nendsolid m\n";
const std::string manifest = "<package><name>rb</name></package>";

bool directory_link(const include_tree::tree &held, const std::string &target, const std::string &link)
{
    std::filesystem::create_directories((held.root() / link).parent_path());
    std::error_code error;
    std::filesystem::create_directory_symlink(held.root() / target, held.root() / link, error);
    return !error;
}

std::filesystem::path rosbuild_package(const include_tree::tree &held)
{
    held.write("repos/rb/part.xacro", include_tree::binds("linked"));
    held.write("repos/rb/c.yaml", "name: linked\n");
    return held.write("repos/rb/meshes/x.stl", solid);
}

beside_root_fixture::load_outcome loaded(const std::filesystem::path &document, meios::source_stack &sources, meios::capturing_log_sink &log)
{
    return meios::load(document, meios::load_options{}, sources, log);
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

void hits_package(meios::ros_package_source &ros, const std::filesystem::path &real)
{
    CHECK(ros_test::has_package(ros.packages(), "rb"));
    for(const std::string_view relative : {ros_test::mesh, std::string_view()})
    {
        const meios::source_lookup_result hit = ros.try_locate("rb", relative);
        REQUIRE(hit.has_value());
        CHECK(hit->has_value());
    }
    CHECK(ros.answers("rb", ros_test::mesh));
    CHECK(ros.path_of("rb", ros_test::mesh).has_value());
    ros_test::require_authorized(ros.locate("rb", ros_test::mesh), real, real);
}

}

TEST_CASE("a ROS_PACKAGE_PATH entry linking to a package outside every root whose only manifest is a manifest.xml loads its package mesh, both includes and auxiliary "
          "document, and its lookups hit",
          "[ros][link][manifest_xml]")
{
    const include_tree::tree held;
    held.write("repos/rb/manifest.xml", manifest);
    const std::filesystem::path mesh = rosbuild_package(held);
    if(!directory_link(held, "repos/rb", "ws/rb"))
        SKIP("this host cannot create a symlink");
    meios::log_sink silent;
    meios::capturing_log_sink log{silent};
    meios::source_stack sources{meios::ros_package_source({held.root() / "ws"}, {}, log)};

    CHECK(resolves_to(loaded(mesh_document(held, "package://rb/meshes/x.stl"), sources, log), mesh));
    CHECK(loads_link(loaded(held.write("doc/package.xacro", include_tree::reads_leaf("package://rb/part.xacro")), sources, log), "linked"));
    CHECK(loads_link(loaded(held.write("doc/find.xacro", include_tree::reads_leaf("$(find rb)/part.xacro")), sources, log), "linked"));
#ifdef MEIOS_HAS_YAML
    CHECK(loads_link(loaded(beside_root_fixture::yaml_document(held, "doc/yaml.xacro", "package://rb/c.yaml"), sources, log), "linked"));
#endif
    meios::log_sink quiet;
    meios::ros_package_source ros({held.root() / "ws"}, {}, quiet);
    hits_package(ros, held.root() / "repos" / "rb");
}

TEST_CASE("a ROS_PACKAGE_PATH entry linking to a package outside every root whose manifest.xml is itself a link elsewhere refuses its package mesh and include as "
          "uncontained at their line",
          "[ros][link][manifest_xml]")
{
    const include_tree::tree held;
    rosbuild_package(held);
    const std::filesystem::path real = held.write("elsewhere/rb/manifest.xml", manifest);
    if(!include_tree::linked(real, held.root() / "repos" / "rb" / "manifest.xml") || !directory_link(held, "repos/rb", "ws/rb"))
        SKIP("this host cannot create a symlink");
    meios::log_sink silent;
    meios::capturing_log_sink log{silent};
    meios::source_stack sources{meios::ros_package_source({held.root() / "ws"}, {}, log)};
    meios::ros_package_source ros({held.root() / "ws"}, {}, silent);

    CHECK(ros_test::has_package(ros.packages(), "rb"));
    const meios::source_lookup_result hit = ros.try_locate("rb", ros_test::mesh);
    REQUIRE_FALSE(hit.has_value());
    CHECK(hit.error().operation == meios::operation_kind::contain);
    const std::filesystem::path mesh = mesh_document(held, "package://rb/meshes/x.stl");
    CHECK(refused_at(loaded(mesh, sources, log), mesh));
    const std::filesystem::path include = held.write("doc/required.xacro", include_tree::reads_leaf("package://rb/part.xacro"));
    CHECK(refused_at(loaded(include, sources, log), include));
}
