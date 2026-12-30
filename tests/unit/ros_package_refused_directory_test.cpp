#include "xacro_include_tree.h"
#include "load_beside_root_fixture.h"

#include <meios/ros/ros_package_source.h>

#include <meios/urdf.h>

#include <meios/io/source_stack.h>
#include <meios/io/directory_source.h>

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

const std::string solid         = "solid m\nendsolid m\n";
const std::string manifest_text = "<package format=\"3\"><name>p</name></package>";
const std::string required_text = include_tree::reads_leaf("package://p/part.xacro");

bool directory_link(const include_tree::tree &held, const std::string &target, const std::string &link)
{
    std::filesystem::create_directories((held.root() / link).parent_path());
    std::error_code error;
    std::filesystem::create_directory_symlink(held.root() / target, held.root() / link, error);
    return !error;
}

bool shared_as(const include_tree::tree &held, const std::string &target)
{
    held.write("prefix/share/ament_index/resource_index/packages/p", "");
    return directory_link(held, target, "prefix/share/p");
}

std::filesystem::path lower_package(const include_tree::tree &held)
{
    held.write("r2/p/package.xml", manifest_text);
    held.write("r2/p/part.xacro", include_tree::binds("lower"));
    held.write("r2/p/c.yaml", "name: lower\n");
    return held.write("r2/p/meshes/m.stl", solid);
}

meios::source_stack ros_over_lower(const include_tree::tree &held, meios::log_sink &log)
{
    return meios::source_stack{meios::ros_package_source({}, {held.root() / "prefix"}, log), meios::directory_source{held.root() / "r2", log}};
}

beside_root_fixture::load_outcome loaded(const std::filesystem::path &document, meios::source_stack &sources, meios::capturing_log_sink &log,
                                         const meios::urdf_load_options &options = {})
{
    return meios::load_urdf(document, options, sources, log);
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

template<typename Layer>
void refuses_package(Layer &layer)
{
    for(const std::string_view relative : {std::string_view("meshes/m.stl"), std::string_view()})
    {
        const meios::source_lookup_result hit = layer.try_locate("p", relative);
        REQUIRE_FALSE(hit.has_value());
        CHECK(hit.error().operation == meios::operation_kind::contain);
    }
    CHECK_FALSE(layer.answers("p", "meshes/m.stl"));
    CHECK_FALSE(layer.path_of("p", "meshes/m.stl").has_value());
}

}

TEST_CASE("a ROS layer whose ament share directory for a package links out of every root refuses its package mesh, include and auxiliary document as uncontained at their line, "
          "and no lower layer's copy is read",
          "[ros][link][ros_refused]")
{
    const include_tree::tree held;
    held.write("outside/p/part.xacro", include_tree::binds("outside"));
    held.write("outside/p/meshes/m.stl", solid);
    held.write("outside/p/c.yaml", "name: outside\n");
    if(!shared_as(held, "outside/p"))
        SKIP("this host cannot create a symlink");
    lower_package(held);
    meios::log_sink silent;
    meios::capturing_log_sink log{silent};
    meios::source_stack sources = ros_over_lower(held, log);

    const std::filesystem::path mesh = mesh_document(held, "package://p/meshes/m.stl");
    for(const meios::missing_asset on : {meios::missing_asset::fail, meios::missing_asset::warn, meios::missing_asset::skip})
    {
        meios::urdf_load_options options;
        options.on_missing = on;
        CHECK(refused_at(loaded(mesh, sources, log, options), mesh));
    }
    const std::filesystem::path include = held.write("doc/required.xacro", required_text);
    CHECK(refused_at(include_tree::expand_file(include, sources, log), include));
    CHECK(refused_at(loaded(include, sources, log), include));
#ifdef MEIOS_HAS_YAML
    const std::filesystem::path yaml = beside_root_fixture::yaml_document(held, "doc/yaml.xacro", "package://p/c.yaml");
    CHECK(refused_at(loaded(yaml, sources, log), yaml));
#endif
}

TEST_CASE("a ROS layer whose ament share directory for a package links out of every root to an empty directory refuses a package include and a find-led include as uncontained "
          "at their line through expand and load, optional or not, and no lower layer's copy is read",
          "[ros][link][ros_refused]")
{
    const include_tree::tree held;
    std::filesystem::create_directories(held.root() / "outside" / "p");
    if(!shared_as(held, "outside/p"))
        SKIP("this host cannot create a symlink");
    lower_package(held);
    meios::log_sink silent;
    meios::capturing_log_sink log{silent};
    meios::source_stack sources = ros_over_lower(held, log);

    for(const std::string filename : {"package://p/part.xacro", "$(find p)/part.xacro"})
    {
        const std::filesystem::path required = held.write("doc/required.xacro", include_tree::reads_leaf(filename));
        const std::filesystem::path optional =
                held.write("doc/optional.xacro", include_tree::robot("<xacro:include filename=\"" + filename + "\" optional=\"true\"/><link name=\"kept\"/>"));
        for(const std::filesystem::path &document : {required, optional})
        {
            CHECK(refused_at(include_tree::expand_file(document, sources, log), document));
            CHECK(refused_at(loaded(document, sources, log), document));
        }
    }
}

TEST_CASE("a ROS layer judges a package lookup against the share directory it found the package under, as a directory layer judges one against its root", "[ros][link][ros_refused]")
{
    const include_tree::tree held;
    held.write("outside/p/meshes/m.stl", solid);
    if(!shared_as(held, "outside/p") || !directory_link(held, "outside/p", "r1/p"))
        SKIP("this host cannot create a symlink");
    meios::log_sink log;
    meios::ros_package_source ros({}, {held.root() / "prefix"}, log);
    meios::directory_source directory{held.root() / "r1", log};

    refuses_package(ros);
    refuses_package(directory);
}

TEST_CASE("a ROS layer whose ament share directory for a package is a link to nothing is not found, so the next layer answers the package include, the find-led include and the mesh",
          "[ros][link][ros_refused]")
{
    const include_tree::tree held;
    if(!shared_as(held, "gone/p"))
        SKIP("this host cannot create a symlink");
    const std::filesystem::path lower = lower_package(held);
    meios::log_sink silent;
    meios::capturing_log_sink log{silent};
    meios::source_stack sources = ros_over_lower(held, log);

    CHECK(loads_link(loaded(held.write("doc/package.xacro", required_text), sources, log), "lower"));
    CHECK(loads_link(loaded(held.write("doc/find.xacro", include_tree::reads_leaf("$(find p)/part.xacro")), sources, log), "lower"));
    CHECK(resolves_to(loaded(mesh_document(held, "package://p/meshes/m.stl"), sources, log), lower));
}

TEST_CASE("a ROS_PACKAGE_PATH entry whose package directory links out of every root refuses its package mesh and include as uncontained at their line, though its manifest names "
          "the package",
          "[ros][link][ros_refused]")
{
    const include_tree::tree held;
    held.write("outside/p/part.xacro", include_tree::binds("outside"));
    held.write("outside/p/meshes/m.stl", solid);
    const std::filesystem::path manifest = held.write("elsewhere/p/package.xml", manifest_text);
    if(!include_tree::linked(manifest, held.root() / "outside" / "p" / "package.xml") || !directory_link(held, "outside/p", "ws/p"))
        SKIP("this host cannot create a symlink");
    meios::log_sink silent;
    meios::capturing_log_sink log{silent};
    meios::source_stack sources{meios::ros_package_source({held.root() / "ws"}, {}, log)};

    const std::filesystem::path mesh = mesh_document(held, "package://p/meshes/m.stl");
    CHECK(refused_at(loaded(mesh, sources, log), mesh));
    const std::filesystem::path include = held.write("doc/required.xacro", required_text);
    CHECK(refused_at(loaded(include, sources, log), include));
}
