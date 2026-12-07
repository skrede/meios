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
const std::string manifest = "<package><name>rb</name></package>";

bool directory_link(const include_tree::tree &held, const std::string &target, const std::string &link)
{
    std::filesystem::create_directories((held.root() / link).parent_path());
    std::error_code error;
    std::filesystem::create_directory_symlink(held.root() / target, held.root() / link, error);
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

    CHECK(resolves_to(meios::load(document, meios::load_options{}, sources, log), real));
    CHECK(resolves_to(meios::load(document, beside_root_fixture::rooted(held)), real));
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
        CHECK(refused_at(meios::load(document, meios::load_options{}, sources, log), document));
    }
}
