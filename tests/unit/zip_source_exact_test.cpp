#include "error_sink.h"
#include "xacro_include_tree.h"
#include "zip_source_fixture.h"
#include "load_served_document_fixture.h"

#include <meios/source_zip/zip_source.h>

#include <meios/io/source_lookup.h>
#include <meios/io/resolved_asset.h>
#include <meios/io/served_reference.h>

#include <meios/diagnostic/missing_asset.h>
#include <meios/diagnostic/diagnostic_code.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <optional>
#include <filesystem>
#include <string_view>

using zip_source_fixture::arm;
using zip_source_fixture::entry;
using zip_source_fixture::opened;
using served_document_fixture::layered;

namespace
{

// "Ä" composed as U+00C4, and decomposed as A with U+0308.
const std::string composed   = "\xC3\x84.stl";
const std::string decomposed = "A\xCC\x88.stl";

void misses(meios::zip_source &zip, std::string_view package, std::string_view relative)
{
    INFO("asked for \"" << package << "\" and \"" << relative << '"');
    CHECK_FALSE(zip.answers(package, relative));
    CHECK_FALSE(zip.path_of(package, relative).has_value());
    CHECK_FALSE(zip.locate(package, relative).has_value());
    const meios::source_lookup_result typed = zip.try_locate(package, relative);
    REQUIRE(typed.has_value());
    CHECK_FALSE(typed->has_value());
}

std::filesystem::path finds(meios::zip_source &zip, std::string_view package, std::string_view relative)
{
    INFO("asked for \"" << package << "\" and \"" << relative << '"');
    CHECK(zip.answers(package, relative));
    const std::optional<meios::resolved_asset> located = zip.locate(package, relative);
    const meios::source_lookup_result typed            = zip.try_locate(package, relative);
    REQUIRE(located.has_value());
    REQUIRE(typed.has_value());
    REQUIRE(typed->has_value());
    CHECK((*typed)->path() == located->path());
    CHECK(zip.path_of(package, relative) == located->path());
    CHECK(std::filesystem::exists(located->path()));
    return located->path();
}

}

TEST_CASE("a name differing in case is a miss whatever the disk folds", "[io][zip]")
{
    const include_tree::tree held;
    error_sink_test::error_sink heard;
    meios::zip_source zip = opened(held, arm(), heard);

    finds(zip, "arm", "meshes/link.stl");
    misses(zip, "ARM", "meshes/link.stl");
    misses(zip, "ARM", "");
    misses(zip, "arm", "Meshes/link.stl");
    misses(zip, "arm", "meshes/LINK.stl");
    CHECK(heard.errors.empty());
}

TEST_CASE("a load naming another case refuses as unresolved", "[io][zip]")
{
    for(const std::string_view uri : {"package://ARM/meshes/link.stl", "package://arm/Meshes/link.stl", "package://arm/meshes/LINK.stl"})
        DYNAMIC_SECTION(uri)
        {
            const include_tree::tree held;
            layered stack;
            stack.source(opened(held, {{"arm/top.urdf", served_document_fixture::writing(uri)}, {"arm/meshes/link.stl", "solid"}}, stack.log()));
            meios::urdf_load_options opts;
            opts.on_missing                          = meios::missing_asset::fail;
            const asset_places_fixture::attempt made = stack.load(meios::served_reference{"arm", "top.urdf"}, opts);
            REQUIRE_FALSE(made.loaded.has_value());
            CHECK(made.loaded.error().code == meios::diagnostic_code::unresolved_asset);
        }
}

TEST_CASE("a name outside ASCII is found by its bytes and by no other normalization", "[io][zip]")
{
    const include_tree::tree held;
    error_sink_test::error_sink heard;
    meios::zip_source zip = opened(held, {{"arm/" + composed, "composed"}}, heard);

    CHECK(include_tree::read_file(finds(zip, "arm", composed)) == "composed");
    misses(zip, "arm", decomposed);
    misses(zip, "arm", "\xC3\xA4.stl");
}

TEST_CASE("a requested path is walked over the folders the archive holds", "[io][zip]")
{
    const include_tree::tree held;
    error_sink_test::error_sink heard;
    meios::zip_source zip = opened(held, arm(), heard);

    const std::filesystem::path document = finds(zip, "arm", "urdf/arm.urdf");
    CHECK(finds(zip, "arm", "meshes/../urdf/arm.urdf") == document);
    CHECK(finds(zip, "arm", "./urdf/./arm.urdf") == document);
    for(const std::string_view relative :
        {"missing/../urdf/arm.urdf", "../arm/urdf/arm.urdf", "..", "meshes/link.stl/", "meshes/link.stl/../link.stl", "/urdf/arm.urdf", "meshes\\link.stl"})
        misses(zip, "arm", relative);
    CHECK(heard.errors.empty());
}

TEST_CASE("an empty path names the package directory and a folder answers with or without its slash", "[io][zip]")
{
    const include_tree::tree held;
    error_sink_test::error_sink heard;
    meios::zip_source zip = opened(held, arm(), heard);

    const std::filesystem::path package = finds(zip, "arm", "");
    CHECK(std::filesystem::is_directory(package));
    CHECK(finds(zip, "arm", "meshes") == package / "meshes");
    CHECK(finds(zip, "arm", "meshes/") == package / "meshes");
    CHECK(finds(zip, "arm", "materials/textures") == package / "materials" / "textures");
}

TEST_CASE("an archive with no entries opens and serves no package", "[io][zip]")
{
    const include_tree::tree held;
    error_sink_test::error_sink heard;
    meios::zip_source zip = opened(held, {}, heard);

    CHECK(zip.opened());
    CHECK(zip.packages().empty());
    misses(zip, "arm", "urdf/arm.urdf");
    misses(zip, "", "");
    CHECK(heard.errors.empty());
}

TEST_CASE("an archive with one entry serves it, an empty file too", "[io][zip]")
{
    const include_tree::tree held;
    error_sink_test::error_sink heard;
    meios::zip_source zip = opened(held, {{"arm/empty.txt", ""}}, heard);

    const std::filesystem::path file = finds(zip, "arm", "empty.txt");
    CHECK(std::filesystem::is_regular_file(file));
    CHECK(std::filesystem::file_size(file) == 0);
    CHECK(heard.errors.empty());
}

TEST_CASE("an empty package name is a miss and an archive given as an empty path refuses", "[io][zip]")
{
    const include_tree::tree held;
    error_sink_test::error_sink heard;
    meios::zip_source zip = opened(held, arm(), heard);
    misses(zip, "", "");
    misses(zip, "", "arm/meshes/link.stl");
    CHECK(heard.errors.empty());

    CHECK_FALSE(zip_source_fixture::opened_at({}, heard).opened());
    REQUIRE(heard.errors.size() == 1);
    CHECK(heard.errors.front().code == meios::diagnostic_code::unreadable_archive);
}

TEST_CASE("another case is missing on every road a document reads a file by", "[io][zip][xacro]")
{
    std::vector<std::string> bodies;
    for(const std::string at : {"$(find arm)/", "", "../arm/", "package://arm/"})
    {
        bodies.push_back(include_tree::include(at + "Part.xacro"));
        bodies.push_back(asset_origin_fixture::link_of("a", asset_origin_fixture::mesh(at + "meshes/Link.stl")));
        bodies.push_back("<link name=\"${xacro.load_yaml('" + at + "Name.yaml')['name']}\"/>");
    }
    meios::urdf_load_options opts;
    opts.on_missing = meios::missing_asset::fail;
    for(const std::string &body : bodies)
    {
        CAPTURE(body);
        const include_tree::tree held;
        layered stack;
        stack.source(opened(held, {{"arm/top.xacro", include_tree::robot(body)}, {"arm/part.xacro", include_tree::robot("")}, {"arm/name.yaml", "name: a"}, {"arm/meshes/link.stl", ""}},
                            stack.log()));
        const asset_places_fixture::attempt made = stack.load(meios::served_reference{"arm", "top.xacro"}, opts);
        REQUIRE_FALSE(made.loaded.has_value());
        CHECK(made.loaded.error().code != meios::diagnostic_code::uncontained_asset);
    }
}
