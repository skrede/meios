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
#include <vector>
#include <algorithm>
#include <filesystem>
#include <string_view>
#include <system_error>

using beside_root_fixture::loads_link;
using beside_root_fixture::resolves_to;
using beside_root_fixture::mesh_document;

namespace
{

const std::string solid    = "solid m\nendsolid m\n";
const std::string manifest = "<package><description brief=\"rb\">rb</description><author>a</author><license>BSD</license><depend package=\"roscpp\"/></package>";
const std::string catkin   = "<package><name>rb</name></package>";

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

TEST_CASE("packages directly under a ROS_PACKAGE_PATH entry whose only manifest is a manifest.xml are found by their directory's name, whether the manifest has no name "
          "element or a different one, and a package mesh loads",
          "[ros][manifest_xml]")
{
    const include_tree::tree held;
    held.write("ws/rb/manifest.xml", manifest);
    const std::filesystem::path mesh = held.write("ws/rb/meshes/x.stl", solid);
    held.write("ws/dir/manifest.xml", "<package><name>other</name></package>");
    meios::log_sink silent;
    meios::capturing_log_sink log{silent};
    meios::source_stack sources{meios::ros_package_source({held.root() / "ws"}, {}, log)};
    meios::ros_package_source ros({held.root() / "ws"}, {}, silent);

    CHECK(resolves_to(loaded(mesh_document(held, "package://rb/meshes/x.stl"), sources, log), mesh));
    CHECK(ros_test::has_package(ros.packages(), "rb"));
    CHECK(ros_test::has_package(ros.packages(), "dir"));
    CHECK_FALSE(ros_test::has_package(ros.packages(), "other"));
    ros_test::require_authorized(ros.locate("rb", ros_test::mesh), held.root() / "ws", held.root() / "ws" / "rb");
}

TEST_CASE("a package a ROS_PACKAGE_PATH entry reaches through a directory link, whose only manifest is a manifest.xml, is named after the link", "[ros][link][manifest_xml]")
{
    const include_tree::tree held;
    held.write("repos/rb/manifest.xml", manifest);
    held.write("repos/rb/meshes/x.stl", solid);
    if(!directory_link(held, "repos/rb", "ws/alias"))
        SKIP("this host cannot create a symlink");
    meios::log_sink silent;
    meios::ros_package_source ros({held.root() / "ws"}, {}, silent);
    const std::filesystem::path real = held.root() / "repos" / "rb";

    CHECK_FALSE(ros_test::has_package(ros.packages(), "rb"));
    ros_test::require_authorized(ros.locate("alias", ros_test::mesh), real, real);
}

TEST_CASE("a directory under a ROS_PACKAGE_PATH entry whose manifest.xml does not parse is not listed, and discovery warns that it could not parse it", "[ros][manifest_xml]")
{
    const include_tree::tree held;
    held.write("ws/bad/manifest.xml", "<package><description>");
    held.write("ws/bad/meshes/x.stl", solid);
    meios::log_sink silent;
    meios::capturing_log_sink log{silent};
    const meios::ros_package_source ros({held.root() / "ws"}, {}, log);
    const std::vector<meios::captured_diagnostic> records = log.records();
    const std::string warning = "could not parse the ROS package manifest \"" + (held.root() / "ws" / "bad" / "manifest.xml").string() + "\"; its directory is not listed";

    CHECK_FALSE(ros_test::has_package(ros.packages(), "bad"));
    CHECK(std::ranges::any_of(records, [&](const meios::captured_diagnostic &record) { return record.message == warning; }));
}

TEST_CASE("a ROS_PACKAGE_PATH entry linking to a package outside every root that holds a package.xml and a manifest.xml linked elsewhere admits the package's own directory alone",
          "[ros][link][manifest_xml]")
{
    const include_tree::tree held;
    held.write("repos/rb/package.xml", catkin);
    held.write("repos/rb/meshes/x.stl", solid);
    const std::filesystem::path linked_manifest = held.write("elsewhere/rb/manifest.xml", manifest);
    const std::filesystem::path out             = held.write("elsewhere/rb/meshes/x.stl", solid);
    if(!include_tree::linked(linked_manifest, held.root() / "repos" / "rb" / "manifest.xml") || !include_tree::linked(out, held.root() / "repos" / "rb" / "meshes" / "out.stl") ||
       !directory_link(held, "repos/rb", "ws/rb"))
        SKIP("this host cannot create a symlink");
    meios::log_sink silent;
    meios::ros_package_source ros({held.root() / "ws"}, {}, silent);
    const std::filesystem::path own = held.root() / "repos" / "rb";

    const meios::source_lookup_result hit = ros.try_locate("rb", "meshes/out.stl");
    REQUIRE_FALSE(hit.has_value());
    CHECK(hit.error().operation == meios::operation_kind::contain);
    ros_test::require_authorized(ros.locate("rb", ros_test::mesh), own, own);
}
