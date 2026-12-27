#include "error_sink.h"
#include "xacro_include_tree.h"
#include "zip_source_fixture.h"
#include "load_asset_places_fixture.h"
#include "load_served_document_fixture.h"

#include <meios/source_zip/zip_errc.h>
#include <meios/source_zip/zip_layout.h>
#include <meios/source_zip/zip_source.h>

#include <meios/io/source_lookup.h>
#include <meios/io/served_reference.h>

#include <meios/diagnostic/diagnostic_code.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <filesystem>
#include <string_view>

using meios::zip_layout;
using zip_source_fixture::opened;
using zip_source_fixture::archived;
using served_document_fixture::layered;
using served_document_fixture::mesh_bytes;

namespace
{

using names = std::vector<std::string>;

// What a source host makes of a repository: one folder, named after a commit, around everything.
std::string repository()
{
    const std::string top = "arm_description-1a2b/";
    return archived({{top, ""},
                     {top + "README.md", "read"},
                     {top + "package.xml", "<package><name>arm_description</name></package>"},
                     {top + "urdf/arm.urdf", asset_places_fixture::part_writing("package://arm_description/meshes/link.stl")},
                     {top + "meshes/link.stl", "solid link"},
                     {top + "meshes/hand/palm.stl", "solid palm"}});
}

names packages_of(const std::string &archive, const zip_layout &layout)
{
    const include_tree::tree held;
    error_sink_test::error_sink heard;
    const meios::zip_source zip = opened(held, archive, layout, heard);
    CHECK(zip.opened());
    CHECK(heard.errors.empty());
    return zip.packages();
}

std::string served(const std::string &archive, const zip_layout &layout, std::string_view package, std::string_view relative)
{
    const include_tree::tree held;
    error_sink_test::error_sink heard;
    meios::zip_source zip                   = opened(held, archive, layout, heard);
    const meios::source_lookup_result found = zip.try_locate(package, relative);
    CHECK(heard.errors.empty());
    CHECK(zip.answers(package, relative) == (found && found->has_value()));
    return found && *found ? include_tree::read_file((*found)->path()) : "missing";
}

void refuses(const std::string &archive, const zip_layout &layout, std::string_view named)
{
    const include_tree::tree held;
    error_sink_test::error_sink heard;
    meios::zip_source zip = opened(held, archive, layout, heard);
    CHECK_FALSE(zip.opened());
    CHECK(zip.packages().empty());
    REQUIRE(heard.errors.size() == 1);
    INFO(heard.errors.front().message);
    CHECK(heard.errors.front().code == meios::diagnostic_code::archive_entry_refused);
    CHECK(heard.errors.front().message.find('\'' + std::string(named) + '\'') != std::string::npos);
    CHECK(heard.errors.front().loc.file.filename() == "robot.zip");

    const meios::source_lookup_result found = zip.try_locate("arm", "");
    REQUIRE_FALSE(found.has_value());
    CHECK(found.error().native == meios::zip_errc::refused_archive);
}

}

TEST_CASE("one archive is served by its top folder, as a package of a given name, or by the folders of an inner one", "[io][zip]")
{
    CHECK(packages_of(repository(), zip_layout::by_folder()) == names{"arm_description-1a2b"});
    CHECK(packages_of(repository(), zip_layout::one_package("arm_description", "arm_description-1a2b")) == names{"arm_description"});
    CHECK(packages_of(repository(), zip_layout::by_folder("arm_description-1a2b")) == names{"meshes", "urdf"});
    CHECK(packages_of(repository(), zip_layout::by_folder("arm_description-1a2b/")) == names{"meshes", "urdf"});
    CHECK(packages_of(repository(), zip_layout::by_folder("arm_description-1a2b/meshes")) == names{"hand"});

    CHECK(served(repository(), zip_layout::by_folder(), "arm_description-1a2b", "meshes/link.stl") == "solid link");
    CHECK(served(repository(), zip_layout::one_package("arm", "arm_description-1a2b/meshes/"), "arm", "hand/palm.stl") == "solid palm");
    CHECK(served(repository(), zip_layout::by_folder("arm_description-1a2b"), "meshes", "hand/palm.stl") == "solid palm");
}

TEST_CASE("a repository archive loads under the package's real name", "[io][zip]")
{
    const include_tree::tree held;
    layered stack;
    stack.source(opened(held, repository(), zip_layout::one_package("arm_description", "arm_description-1a2b"), stack.log()));

    const asset_places_fixture::attempt made = stack.load(meios::served_reference{"arm_description", "urdf/arm.urdf"});
    CHECK(mesh_bytes(made, "a") == "solid link");
    CHECK(made.records.empty());
}

TEST_CASE("a whole archive is one package, with the files at its top", "[io][zip]")
{
    const std::string flat = archived({{"./arm.urdf", "robot"}, {"meshes/link.stl", "solid link"}});
    for(const zip_layout &layout : {zip_layout::one_package("arm"), zip_layout::one_package("arm", "")})
    {
        CHECK(packages_of(flat, layout) == names{"arm"});
        CHECK(served(flat, layout, "arm", "arm.urdf") == "robot");
        CHECK(served(flat, layout, "arm", "meshes/link.stl") == "solid link");
        CHECK(served(flat, layout, "meshes", "link.stl") == "missing");
    }
}

TEST_CASE("an archive or an inner folder holding nothing is an empty package", "[io][zip]")
{
    const include_tree::tree held;
    error_sink_test::error_sink heard;
    for(const auto &[archive, inner] : {zip_source_fixture::entry{archived({}), ""}, {archived({{"src/", ""}}), "src"}})
    {
        meios::zip_source zip                   = opened(held, archive, zip_layout::one_package("arm", inner), heard);
        const meios::source_lookup_result found = zip.try_locate("arm", "");
        CHECK(zip.packages() == names{"arm"});
        REQUIRE((found && found->has_value()));
        CHECK(std::filesystem::is_empty((*found)->path()));
    }
    CHECK(packages_of(archived({}), zip_layout::by_folder("")).empty());
    CHECK(packages_of(archived({{"src/", ""}}), zip_layout::by_folder("src")).empty());
    CHECK(heard.errors.empty());
}

TEST_CASE("a file outside every package of the layout is not served", "[io][zip]")
{
    const std::string two = archived({{"top.stl", "top"}, {"src/in.stl", "in"}, {"src/arm/a.stl", "a"}, {"src2/b.stl", "b"}});
    CHECK(packages_of(two, zip_layout::by_folder("src")) == names{"arm"});
    CHECK(served(two, zip_layout::by_folder(), "", "top.stl") == "missing");
    CHECK(served(two, zip_layout::by_folder("src"), "arm", "../in.stl") == "missing");
    CHECK(served(two, zip_layout::one_package("src", "src"), "src", "../top.stl") == "missing");
    CHECK(served(two, zip_layout::one_package("src", "src"), "src2", "b.stl") == "missing");
    CHECK(served(two, zip_layout::one_package("src", "src"), "src", "in.stl") == "in");
}

TEST_CASE("an inner folder the archive does not hold refuses it, naming the folder", "[io][zip]")
{
    for(const std::string_view inner : {"other", "Arm_description-1a2b", "arm_description-1a2b/README.md", "arm_description", "arm_description-1a2b/..", "../x",
                                        "./arm_description-1a2b", "/", "/arm_description-1a2b", "arm_description-1a2b//", "."})
    {
        refuses(repository(), zip_layout::by_folder(std::string(inner)), inner);
        refuses(repository(), zip_layout::one_package("arm", std::string(inner)), inner);
    }
    refuses(archived({}), zip_layout::by_folder("src"), "src");
}

TEST_CASE("a package name that is no portable name of one folder refuses the archive", "[io][zip]")
{
    for(const std::string_view name : {"", "a/b", "a/", "/a", "..", ".", "...", "CON", "arm.", "a:b", "C:", "a\\b"})
        refuses(repository(), zip_layout::one_package(std::string(name)), name);
}
