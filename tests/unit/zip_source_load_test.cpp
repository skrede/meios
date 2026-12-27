#include "error_sink.h"
#include "xacro_include_tree.h"
#include "zip_source_fixture.h"
#include "load_served_document_fixture.h"

#include <meios/source_zip/zip_source.h>

#include <meios/io/package_source.h>
#include <meios/io/resolved_asset.h>
#include <meios/io/served_reference.h>

#include <meios/diagnostic/diagnostic_code.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <utility>
#include <optional>
#include <filesystem>
#include <string_view>

using zip_source_fixture::arm;
using zip_source_fixture::opened;
using zip_source_fixture::archived;
using zip_source_fixture::opened_at;
using served_document_fixture::layered;
using served_document_fixture::mesh_bytes;

namespace
{

const meios::served_reference document{"arm", "urdf/arm.urdf"};

void refuses_unreadable(const std::filesystem::path &archive, std::string_view name)
{
    error_sink_test::error_sink heard;
    meios::zip_source zip = opened_at(archive, heard);
    REQUIRE(heard.errors.size() == 1);
    CHECK(heard.errors.front().code == meios::diagnostic_code::unreadable_archive);
    CHECK(heard.errors.front().message.find(name) != std::string::npos);
    CHECK_FALSE(zip.opened());
    CHECK(zip.packages().empty());
    CHECK_FALSE(zip.answers("arm", "urdf/arm.urdf"));

    layered stack;
    stack.source(std::move(zip));
    CHECK_FALSE(stack.load(document).loaded.has_value());
}

}

TEST_CASE("a description and its mesh load out of a zip file", "[io][zip]")
{
    const include_tree::tree held;
    layered stack;
    stack.source(opened(held, arm(), stack.log()));

    const asset_places_fixture::attempt made = stack.load(document);
    CHECK(mesh_bytes(made, "a") == std::string("solid\0link", 10));
    CHECK(made.records.empty());
}

TEST_CASE("the first lookup into a package unpacks the files no document named", "[io][zip]")
{
    const include_tree::tree held;
    error_sink_test::error_sink heard;
    meios::zip_source zip = opened(held, arm(), heard);

    const std::optional<meios::resolved_asset> mesh = zip.locate("arm", "meshes/link.stl");
    REQUIRE(mesh.has_value());
    CHECK(include_tree::read_file(mesh->path().parent_path().parent_path() / "materials" / "textures" / "wood.png") == "wood");
    CHECK(mesh->source_root().value() / mesh->source_relative().value() == mesh->path());
    CHECK(heard.errors.empty());
}

TEST_CASE("each folder at the top of an archive is a package", "[io][zip]")
{
    const include_tree::tree held;
    error_sink_test::error_sink heard;
    std::vector<zip_source_fixture::entry> entries = arm();
    entries.push_back({"README.md", "top"});
    entries.push_back({"base/", ""});
    meios::zip_source zip = opened(held, entries, heard);

    CHECK(zip.opened());
    CHECK(zip.packages() == std::vector<std::string>{"arm", "base"});
    CHECK(zip.capabilities().kind == meios::source_kind::directory);
    CHECK(zip.capabilities().package_enumerable);
    CHECK_FALSE(zip.locate("README.md", "").has_value());
    CHECK_FALSE(zip.locate("", "README.md").has_value());
}

TEST_CASE("a compressed entry is served inflated", "[io][zip]")
{
    const include_tree::tree held;
    error_sink_test::error_sink heard;
    const std::string text(100'000, 'x');
    meios::zip_source zip = opened_at(held.write("robot.zip", archived({{"arm/long.txt", text}}, MZ_BEST_COMPRESSION)), heard);

    const std::optional<meios::resolved_asset> found = zip.locate("arm", "long.txt");
    REQUIRE(found.has_value());
    CHECK(include_tree::read_file(found->path()) == text);
}

TEST_CASE("a file that is no zip and a path naming no file refuse the load with one record", "[io][zip]")
{
    const include_tree::tree held;
    refuses_unreadable(held.write("text.zip", "not an archive"), "text.zip");
    refuses_unreadable(held.write("empty.zip", ""), "empty.zip");
    refuses_unreadable(held.root() / "missing.zip", "missing.zip");
    refuses_unreadable(held.root(), held.root().filename().string());
}

TEST_CASE("a name leading out of its package refuses the archive before anything is unpacked", "[io][zip]")
{
    const include_tree::tree held;
    error_sink_test::error_sink heard;
    std::vector<zip_source_fixture::entry> entries = arm();
    entries.push_back({"arm/../../escape.stl", "out"});
    const meios::zip_source zip = opened(held, entries, heard);

    CHECK_FALSE(zip.opened());
    REQUIRE(heard.errors.size() == 1);
    CHECK(heard.errors.front().code == meios::diagnostic_code::archive_entry_refused);
    CHECK(heard.errors.front().message.find("robot.zip!/arm/../../escape.stl") != std::string::npos);
}
