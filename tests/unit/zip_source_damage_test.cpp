#include "error_sink.h"
#include "xacro_include_tree.h"
#include "zip_source_fixture.h"
#include "load_asset_places_fixture.h"
#include "load_served_document_fixture.h"

#include <meios/source_zip/zip_errc.h>
#include <meios/source_zip/zip_source.h>

#include <meios/io/source_handle.h>
#include <meios/io/source_lookup.h>
#include <meios/io/served_reference.h>

#include <meios/diagnostic/diagnostic_code.h>
#include <meios/diagnostic/operation_failure.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <iterator>
#include <algorithm>
#include <filesystem>
#include <string_view>

using zip_source_fixture::arm;
using zip_source_fixture::blames;
using zip_source_fixture::flipped;
using zip_source_fixture::archived;
using zip_source_fixture::deflated;
using zip_source_fixture::cut_short;
using zip_source_fixture::opened_at;
using asset_places_fixture::noted;
using asset_places_fixture::attempt;
using asset_places_fixture::part_writing;
using served_document_fixture::layered;
using served_document_fixture::written;
using served_document_fixture::mesh_bytes;

namespace
{

// Named by no document of these tests.
const std::string texture = "arm/materials/textures/wood.png";

std::vector<zip_source_fixture::entry> two_packages()
{
    std::vector<zip_source_fixture::entry> entries = arm();
    entries[2].bytes                               = "wood grain, wood grain, wood grain";
    entries.push_back({"base/meshes/link.stl", "solid base"});
    return entries;
}

std::filesystem::path complete_copy(const include_tree::tree &held)
{
    return written(held, "low", {{"arm", "urdf/arm.urdf", part_writing("package://arm/meshes/link.stl")}, {"arm", "meshes/link.stl", "low"}});
}

std::filesystem::path tree_of(layered &stack)
{
    return statement_of(stack.sources().layers().front()).directories.at(0);
}

bool names_the_entry(const noted &record)
{
    return record.code == meios::diagnostic_code::unreadable_archive && record.message.find("robot.zip!/" + texture) != std::string::npos &&
            asset_places_fixture::slashed(record.loc.file.string()).ends_with("robot.zip!/" + texture);
}

void refuses_damaged(const include_tree::tree &held, const attempt &made)
{
    for(const noted &record : made.records)
    {
        UNSCOPED_INFO(meios::to_string(record.code) << ": " << record.message);
        CHECK_FALSE(asset_places_fixture::names(record, held.root() / "low"));
    }
    REQUIRE_FALSE(made.loaded.has_value());
    CHECK(blames(made, meios::zip_errc::damaged_package));
}

void counts_as_damage(const std::filesystem::path &archive)
{
    error_sink_test::error_sink heard;
    meios::zip_source zip = opened_at(archive, heard);
    REQUIRE(zip.opened());

    const meios::source_lookup_result failed = zip.try_locate("arm", "urdf/arm.urdf");
    REQUIRE_FALSE(failed.has_value());
    CHECK(failed.error().native == meios::zip_errc::damaged_package);
    CHECK(failed.error().native.message().find("damaged") != std::string::npos);
    REQUIRE(heard.errors.size() == 1);
    CHECK(heard.errors.front().code == meios::diagnostic_code::unreadable_archive);
    CHECK(heard.errors.front().message.find(archive.filename().string() + "!/" + texture + '\'') != std::string::npos);
    CHECK(std::filesystem::is_empty(zip_source_fixture::tree_of(zip)));
}

void counts_as_damage(const std::string &archive)
{
    const include_tree::tree held;
    counts_as_damage(held.write("robot.zip", archive));
}

void does_not_open(const std::filesystem::path &archive)
{
    error_sink_test::error_sink heard;
    const meios::zip_source zip = opened_at(archive, heard);
    CHECK_FALSE(zip.opened());
    REQUIRE(heard.errors.size() == 1);
    CHECK(heard.errors.front().code == meios::diagnostic_code::unreadable_archive);
}

struct row
{
    std::string_view file;
    bool opens;
};

constexpr row rows[] = {{"wrong_checksum", true}, {"corrupt_deflate", true}, {"ends_early", true},  {"zip64_zero_stored", true},
                        {"truncated", false},     {"not_a_zip", false},      {"empty_file", false}, {"bytes_before", false}};

}

TEST_CASE("one damaged entry no document names refuses its package above a complete copy, and leaves nothing on disk", "[io][zip][source]")
{
    const include_tree::tree held;
    layered stack;
    stack.source(opened_at(held.write("robot.zip", flipped(archived(two_packages()), texture)), stack.log())).directory(complete_copy(held));

    const attempt made = stack.load(meios::served_reference{"arm", "urdf/arm.urdf"});
    refuses_damaged(held, made);
    CHECK(std::ranges::count_if(made.records, names_the_entry) == 1);
    CHECK(std::filesystem::is_empty(tree_of(stack)));
    CHECK(std::distance(std::filesystem::directory_iterator(tree_of(stack).parent_path()), std::filesystem::directory_iterator()) == 1);
}

TEST_CASE("a second load of a damaged package refuses with the record the first one gave", "[io][zip][source]")
{
    const include_tree::tree held;
    layered stack;
    stack.source(opened_at(held.write("robot.zip", flipped(archived(two_packages()), texture)), stack.log())).directory(complete_copy(held));
    const std::filesystem::path finds = held.write("find.xacro", part_writing("$(find arm)/meshes/link.stl"));
    const std::filesystem::path mesh  = held.write("mesh.urdf", part_writing("package://arm/meshes/link.stl"));

    const attempt first  = stack.load(finds);
    const attempt second = stack.load(finds);
    refuses_damaged(held, first);
    refuses_damaged(held, second);
    CHECK(second.loaded.error().message == first.loaded.error().message);
    CHECK(std::ranges::count_if(second.records, names_the_entry) == 1);
    refuses_damaged(held, stack.load(mesh));
}

TEST_CASE("another package of an archive holding a damaged one is served", "[io][zip][source]")
{
    const include_tree::tree held;
    layered stack;
    stack.source(opened_at(held.write("robot.zip", flipped(archived(two_packages()), texture)), stack.log())).directory(complete_copy(held));

    CHECK_FALSE(stack.load(meios::served_reference{"arm", "urdf/arm.urdf"}).loaded.has_value());
    CHECK(mesh_bytes(stack.load(held.write("base.urdf", part_writing("package://base/meshes/link.stl"))), "a") == "solid base");
}

TEST_CASE("a wrong checksum, a corrupt compressed stream and data that ends early are all damage", "[io][zip][source]")
{
    counts_as_damage(flipped(archived(two_packages()), texture));
    counts_as_damage(flipped(deflated(two_packages()), texture));
    counts_as_damage(cut_short(deflated(two_packages()), texture));
}

TEST_CASE("every committed damaged archive refuses its package, or does not open at all", "[io][zip][source]")
{
    zip_source_fixture::covers_every_archive(rows, "damaged");
    for(const row &each : rows)
    {
        CAPTURE(each.file);
        const std::filesystem::path archive = zip_source_fixture::committed("damaged", each.file);
        each.opens ? counts_as_damage(archive) : does_not_open(archive);
    }
}

TEST_CASE("a package that cannot be written is refused with the system's cause and not as damage", "[io][zip][source]")
{
    const include_tree::tree held;
    layered stack;
    stack.source(opened_at(held.write("robot.zip", archived(two_packages())), stack.log())).directory(complete_copy(held));
    std::filesystem::create_directories(tree_of(stack) / "arm" / "in_the_way");

    const attempt made = stack.load(meios::served_reference{"arm", "urdf/arm.urdf"});
    REQUIRE_FALSE(made.loaded.has_value());
    REQUIRE(made.loaded.error().cause.has_value());
    CHECK(made.loaded.error().cause->operation == meios::operation_kind::unpack);
    CHECK(made.loaded.error().cause->native.category() != meios::zip_category());
    CHECK(std::ranges::count(made.records, meios::diagnostic_code::asset_write_failed, &noted::code) == 1);
}
