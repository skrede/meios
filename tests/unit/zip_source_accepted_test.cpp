#include "error_sink.h"
#include "xacro_include_tree.h"
#include "zip_source_fixture.h"

#include <meios/source_zip/zip_errc.h>
#include <meios/source_zip/zip_source.h>

#include <meios/io/source_lookup.h>

#include <meios/diagnostic/diagnostic_code.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <fstream>
#include <optional>
#include <filesystem>
#include <string_view>
#include <system_error>

using zip_source_fixture::committed;
using zip_source_fixture::opened_at;

namespace
{

struct row
{
    std::string_view file;
    std::vector<std::string> packages;
};

const std::vector<row> rows = {
        {"empty_archive", {}},   {"dot_slash_names", {"arm"}}, {"folder_entries", {"__MACOSX", "arm"}}, {"unflagged_utf8", {"arm"}},
        {"long_names", {"arm"}}, {"data_descriptor", {"arm"}}, {"local_name_differs", {"arm"}},         {"bytes_after", {"arm"}},
};

std::string served(meios::zip_source &zip, std::string_view relative)
{
    const std::optional<std::filesystem::path> path = zip.path_of("arm", relative);
    return path ? include_tree::read_file(*path) : "unserved";
}

std::string served_from(std::string_view file, std::string_view relative)
{
    error_sink_test::error_sink heard;
    meios::zip_source zip = opened_at(committed("accepted", file), heard);
    return served(zip, relative);
}

// Windows ends a path at 260 characters unless the system and the program both lift it.
bool disk_holds(const include_tree::tree &held, const std::string &relative)
{
    const std::filesystem::path file = held.root() / relative;
    std::error_code ignored;
    std::filesystem::create_directories(file.parent_path(), ignored);
    return std::ofstream(file).good();
}

std::string long_folder()
{
    std::string folder;
    for(int depth = 0; depth < 5; ++depth)
        folder += std::string(101, 'd') + '/';
    return folder;
}

}

TEST_CASE("every committed odd archive is judged by a row, opens without a word and lists its packages", "[io][zip][source]")
{
    zip_source_fixture::covers_every_archive(rows, "accepted");
    for(const row &each : rows)
    {
        CAPTURE(each.file);
        error_sink_test::error_sink heard;
        const meios::zip_source zip = opened_at(committed("accepted", each.file), heard);
        CHECK(zip.opened());
        CHECK(heard.errors.empty());
        CHECK(zip.packages() == each.packages);
    }
}

TEST_CASE("an odd archive serves the package it holds", "[io][zip][source]")
{
    for(const row &each : rows)
    {
        if(each.packages.empty() || each.file == "long_names")
            continue;
        CAPTURE(each.file);
        CHECK(served_from(each.file, "meshes/link.stl") == "solid link");
        CHECK(served_from(each.file, "urdf/arm.urdf").starts_with("<robot name=\"arm\">"));
    }
}

TEST_CASE("a stored folder entry is a folder, an empty one too, and its lack changes nothing", "[io][zip][source]")
{
    error_sink_test::error_sink heard;
    meios::zip_source zip                            = opened_at(committed("accepted", "folder_entries"), heard);
    const std::optional<std::filesystem::path> empty = zip.path_of("arm", "empty");
    REQUIRE(empty.has_value());
    CHECK(std::filesystem::is_empty(*empty));
    CHECK(zip.answers("__MACOSX", "arm/._arm.urdf"));

    const meios::zip_source bare = opened_at(committed("accepted", "bytes_after"), heard);
    CHECK(bare.answers("arm", "meshes"));
    CHECK_FALSE(bare.answers("arm", "mesh"));
    CHECK_FALSE(bare.answers("arm", "empty"));
}

TEST_CASE("a UTF-8 name is found by its bytes though the archive does not declare the encoding", "[io][zip][source]")
{
    CHECK(served_from("unflagged_utf8", "meshes/\xc3\xa5rm.stl") == "solid extra");
}

TEST_CASE("sizes written after the data and in zip64 fields are read", "[io][zip][source]")
{
    CHECK(served_from("data_descriptor", "materials/textures/wood.png") == "wood grain, wood grain, wood, grain, ring, ring and ring");
}

TEST_CASE("an entry is served under its central name and under no other", "[io][zip][source]")
{
    CHECK(served_from("local_name_differs", "meshes/link.stl") == "solid link");
    CHECK(served_from("local_name_differs", "meshes/other.stl") == "unserved");
}

TEST_CASE("two names that differ past their first 511 bytes are two files", "[io][zip][source]")
{
    const include_tree::tree held;
    error_sink_test::error_sink heard;
    meios::zip_source zip = opened_at(committed("accepted", "long_names"), heard);
    const std::string one = long_folder() + "one.stl";
    const std::string two = long_folder() + "two.stl";
    CHECK(zip.answers("arm", one));
    CHECK(zip.answers("arm", two));

    if(disk_holds(held, "zip/arm/" + one))
    {
        CHECK(served(zip, one) == "solid one");
        CHECK(served(zip, two) == "solid two");
        return;
    }
    const meios::source_lookup_result failed = zip.try_locate("arm", one);
    REQUIRE_FALSE(failed.has_value());
    CHECK(failed.error().native.category() != meios::zip_category());
}

TEST_CASE("a name of very many folders is refused at no more cost than its bytes", "[io][zip][source]")
{
    std::string deep;
    for(int depth = 0; depth < 30000; ++depth)
        deep += "a/";
    std::vector<zip_source_fixture::entry> entries;
    for(const std::string top : {"1/", "2/", "3/", "4/", "5/", "6/", "7/", "8/"})
        entries.push_back({"arm/" + top + deep + "link.stl", "solid"});

    const include_tree::tree held;
    error_sink_test::error_sink heard;
    const meios::zip_source zip = zip_source_fixture::opened(held, entries, heard);
    CHECK_FALSE(zip.opened());
    REQUIRE(heard.errors.size() == 1);
    CHECK(heard.errors.front().code == meios::diagnostic_code::archive_limit_exceeded);
}
