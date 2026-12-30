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
#include <system_error>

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

bool non_regular_package_xml(const include_tree::tree &held, const std::string &form)
{
    const std::filesystem::path link = held.root() / "repos" / "rb" / "package.xml";
    std::error_code error;
    if(form == "dangling")
        std::filesystem::create_symlink(held.root() / "nowhere", link, error);
    else if(form == "loop")
        std::filesystem::create_symlink(link, link, error);
    else
        std::filesystem::create_directory_symlink(held.root() / "elsewhere", link, error);
    return !error;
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

}

TEST_CASE("a directory layer and a configured package root holding a link to a package outside every root whose only manifest is a manifest.xml resolve its package mesh "
          "into the package's real directory",
          "[urdf][load][mesh][link][manifest_xml]")
{
    const include_tree::tree held;
    held.write("repos/rb/manifest.xml", manifest);
    const std::filesystem::path real = held.write("repos/rb/meshes/m.stl", solid);
    if(!directory_link(held, "repos/rb", "root/rb"))
        SKIP("this host cannot create a symlink");
    meios::log_sink silent;
    meios::capturing_log_sink log{silent};
    meios::source_stack sources{meios::directory_source{held.root() / "root", log}};
    const std::filesystem::path document = mesh_document(held, "package://rb/meshes/m.stl");

    CHECK(resolves_to(meios::load_urdf(document, meios::urdf_load_options{}, sources, log), real));
    CHECK(resolves_to(meios::load_urdf(document, beside_root_fixture::rooted(held)), real));
}

TEST_CASE("a package manifest that is a link to a directory admits nothing, so a directory layer's package mesh linked out of every root refuses as uncontained at its line",
          "[urdf][load][mesh][link][manifest_xml]")
{
    for(const std::string name : {"package.xml", "manifest.xml"})
    {
        INFO(name);
        const include_tree::tree held;
        held.write("repos/rb/meshes/m.stl", solid);
        std::filesystem::create_directories(held.root() / "elsewhere");
        std::error_code error;
        std::filesystem::create_directory_symlink(held.root() / "elsewhere", held.root() / "repos" / "rb" / name, error);
        if(error || !directory_link(held, "repos/rb", "root/rb"))
            SKIP("this host cannot create a symlink");
        meios::log_sink silent;
        meios::capturing_log_sink log{silent};
        meios::source_stack sources{meios::directory_source{held.root() / "root", log}};
        const std::filesystem::path document = mesh_document(held, "package://rb/meshes/m.stl");
        CHECK(refused_at(meios::load_urdf(document, meios::urdf_load_options{}, sources, log), document));
    }
}

TEST_CASE("a package linked out of every root that holds a package.xml and a manifest.xml linked elsewhere admits its own directory alone, through a directory layer and a "
          "configured package root",
          "[urdf][load][mesh][link][manifest_xml]")
{
    const include_tree::tree held;
    held.write("repos/rb/package.xml", catkin);
    const std::filesystem::path own             = held.write("repos/rb/meshes/m.stl", solid);
    const std::filesystem::path linked_manifest = held.write("elsewhere/rb/manifest.xml", manifest);
    const std::filesystem::path out             = held.write("elsewhere/rb/meshes/x.stl", solid);
    if(!include_tree::linked(linked_manifest, held.root() / "repos" / "rb" / "manifest.xml") || !include_tree::linked(out, held.root() / "repos" / "rb" / "meshes" / "out.stl") ||
       !directory_link(held, "repos/rb", "root/rb"))
        SKIP("this host cannot create a symlink");
    meios::log_sink silent;
    meios::capturing_log_sink log{silent};
    meios::source_stack sources{meios::directory_source{held.root() / "root", log}};
    const std::filesystem::path document = mesh_document(held, "package://rb/meshes/m.stl");

    CHECK(resolves_to(meios::load_urdf(document, meios::urdf_load_options{}, sources, log), own));
    CHECK(resolves_to(meios::load_urdf(document, beside_root_fixture::rooted(held)), own));
    const std::filesystem::path escaping = mesh_document(held, "package://rb/meshes/out.stl");
    CHECK(refused_at(meios::load_urdf(escaping, meios::urdf_load_options{}, sources, log), escaping));
    CHECK(refused_at(meios::load_urdf(escaping, beside_root_fixture::rooted(held)), escaping));
}

TEST_CASE("a package.xml that dangles, loops or links to a directory leaves a regular manifest.xml beside it to admit the package's real directory, through a directory layer "
          "and a configured package root",
          "[urdf][load][mesh][link][manifest_xml]")
{
    for(const std::string form : {"dangling", "loop", "directory"})
    {
        INFO(form);
        const include_tree::tree held;
        held.write("repos/rb/manifest.xml", manifest);
        const std::filesystem::path own = held.write("repos/rb/meshes/m.stl", solid);
        std::filesystem::create_directories(held.root() / "elsewhere");
        if(!non_regular_package_xml(held, form) || !directory_link(held, "repos/rb", "root/rb"))
            SKIP("this host cannot create a symlink");
        meios::log_sink silent;
        meios::capturing_log_sink log{silent};
        meios::source_stack sources{meios::directory_source{held.root() / "root", log}};
        const std::filesystem::path document = mesh_document(held, "package://rb/meshes/m.stl");
        CHECK(resolves_to(meios::load_urdf(document, meios::urdf_load_options{}, sources, log), own));
        CHECK(resolves_to(meios::load_urdf(document, beside_root_fixture::rooted(held)), own));
    }
}
