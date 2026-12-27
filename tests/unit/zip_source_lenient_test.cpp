#include "xacro_include_tree.h"
#include "zip_source_fixture.h"
#include "load_asset_places_fixture.h"

#include <meios/source_zip/zip_errc.h>
#include <meios/source_zip/zip_layout.h>
#include <meios/source_zip/zip_source.h>
#include <meios/source_zip/zip_options.h>

#include <meios/io/source_lookup.h>

#include <meios/diagnostic/level.h>
#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/diagnostic_code.h>
#include <meios/diagnostic/operation_failure.h>

#include <catch2/catch_test_macros.hpp>

#include <set>
#include <string>
#include <vector>
#include <cstddef>
#include <algorithm>
#include <filesystem>
#include <string_view>

using zip_source_fixture::arm;
using zip_source_fixture::entry;
using zip_source_fixture::flipped;
using zip_source_fixture::tree_of;
using zip_source_fixture::archived;
using zip_source_fixture::committed;
using zip_source_fixture::opened_at;
using zip_source_fixture::accepting_damage;
using asset_places_fixture::noted;

namespace
{

const std::string texture = "materials/textures/wood.png";

struct listened
{
    explicit listened(const std::filesystem::path &archive, const meios::zip_options &options = accepting_damage())
            : records()
            , log(asset_places_fixture::recorder{records})
            , zip(opened_at(archive, log, options))
    {
    }

    std::vector<noted> records;
    meios::log_sink_f<asset_places_fixture::recorder> log;
    meios::zip_source zip;
};

std::vector<std::string> warned(const std::vector<noted> &records)
{
    std::vector<std::string> files;
    for(const noted &each : records)
    {
        INFO(each.message);
        CHECK(each.level == meios::level::warn);
        CHECK(each.code == meios::diagnostic_code::unreadable_archive);
        const std::string file = each.loc.file.generic_string();
        CHECK(each.message.find('\'' + file + '\'') != std::string::npos);
        files.push_back(file.substr(file.find("!/") + 2));
    }
    return files;
}

std::string served(meios::zip_source &zip, const std::string &relative)
{
    const meios::source_lookup_result found = zip.try_locate("arm", relative);
    if(!found)
        return "failed: " + found.error().native.message();
    return *found ? include_tree::read_file((*found)->path()) : "missing";
}

void fails_for_the_entry(meios::zip_source &zip, const std::string &relative)
{
    const meios::source_lookup_result failed = zip.try_locate("arm", relative);
    REQUIRE_FALSE(failed.has_value());
    CHECK(ends_lookup(failed.error()));
    CHECK(failed.error().operation == meios::operation_kind::unpack);
    CHECK(failed.error().native == meios::zip_errc::damaged_entry);
    CHECK_FALSE(zip.path_of("arm", relative).has_value());
    CHECK_FALSE(zip.answers("arm", relative));
    CHECK_FALSE(std::filesystem::exists(tree_of(zip) / "arm" / relative));
}

// What a caller hears and gets back over a lookup of a sound file, for comparing one policy with the other.
std::vector<std::string> told(const std::filesystem::path &archive, const meios::zip_options &options, bool blocked)
{
    listened made(archive, options);
    if(blocked)
        std::filesystem::create_directories(tree_of(made.zip) / "arm" / "in_the_way");
    std::vector<std::string> lines{made.zip.opened() ? "opened" : "refused", served(made.zip, "urdf/arm.urdf")};
    for(const noted &each : made.records)
        lines.push_back(std::string(meios::to_string(each.level)) + ' ' + std::string(meios::to_string(each.code)) + ' ' + each.message);
    return lines;
}

void softens_nothing(const std::filesystem::path &archive, bool blocked = false)
{
    CAPTURE(archive.filename().string());
    const std::vector<std::string> strict = told(archive, {}, blocked);
    CHECK(strict.at(1).starts_with("failed: "));
    CHECK(told(archive, accepting_damage(), blocked) == strict);
}

const std::set<std::string> merely_damaged{"wrong_checksum", "corrupt_deflate", "ends_early", "zip64_zero_stored"};

}

TEST_CASE("an accepted damaged entry costs itself alone, after one warning", "[io][zip][source]")
{
    for(const std::string &file : merely_damaged)
    {
        CAPTURE(file);
        listened made(committed("damaged", file));
        CHECK(served(made.zip, "urdf/arm.urdf").starts_with("<robot"));
        CHECK(warned(made.records) == std::vector<std::string>{"arm/" + texture});
        CHECK(served(made.zip, "meshes/link.stl") != "missing");
        fails_for_the_entry(made.zip, texture);
        CHECK(made.records.size() == 1);

        CHECK_FALSE(made.zip.locate("arm", texture).has_value());
        REQUIRE(made.records.size() == 2);
        CHECK(made.records.back().level == meios::level::error);
        CHECK(made.records.back().message.find(file + ".zip!/arm/" + texture + '\'') != std::string::npos);
    }
}

TEST_CASE("damaged entries are warned of in archive order, whichever of them is asked for", "[io][zip][source]")
{
    const include_tree::tree held;
    listened made(held.write("robot.zip", flipped(flipped(archived(arm()), "arm/" + texture), "arm/meshes/link.stl")));
    fails_for_the_entry(made.zip, texture);
    CHECK(warned(made.records) == std::vector<std::string>{"arm/meshes/link.stl", "arm/" + texture});
    CHECK(served(made.zip, "urdf/arm.urdf") == arm().front().bytes);
}

TEST_CASE("a package of nothing but damaged entries is its folders", "[io][zip][source]")
{
    const include_tree::tree held;
    std::string archive = archived(arm());
    for(const entry &one : arm())
        archive = flipped(archive, one.name);
    listened made(held.write("robot.zip", archive));
    for(const entry &one : arm())
        fails_for_the_entry(made.zip, one.name.substr(4));
    CHECK(made.records.size() == 3);
    CHECK(std::filesystem::is_directory(made.zip.path_of("arm", "materials/textures").value()));
}

TEST_CASE("accepting damage softens no other refusal", "[io][zip][source]")
{
    const include_tree::tree held;
    for(const std::string kind : {"hostile", "damaged"})
        for(const std::filesystem::directory_entry &each : std::filesystem::directory_iterator(std::filesystem::path(MEIOS_ZIP_FIXTURE_DIR) / kind))
            if(!merely_damaged.contains(each.path().stem().string()))
                softens_nothing(each.path());
    softens_nothing(held.write("robot.zip", archived(arm())), true);
}

TEST_CASE("a damaged entry does not hide that its name is another's on this disk", "[io][zip][source]")
{
    const include_tree::tree held;
    std::vector<entry> entries = arm();
    entries.push_back({"arm/a\xcc\x8a", "first"});
    entries.push_back({"arm/\xc3\xa5", "second"});
    const std::filesystem::path archive = held.write("robot.zip", flipped(archived(entries), entries[3].name));
    held.write("a\xcc\x8a", "x");
    if(std::filesystem::exists(held.root() / std::filesystem::path(u8"\u00e5")))
    {
        listened made(archive);
        CHECK(made.zip.try_locate("arm", "").error().native == meios::zip_errc::colliding_entry);
        return;
    }
    listened made(archive);
    fails_for_the_entry(made.zip, "a\xcc\x8a");
    CHECK(served(made.zip, "\xc3\xa5") == "second");
}

TEST_CASE("an accepted damaged manifest is one warning and lists no package", "[io][zip][source]")
{
    const include_tree::tree held;
    const std::vector<entry> entries{{"a/package.xml", "<package><name>arm</name></package>"}, {"b/package.xml", "<package><name>hand</name></package>"}, {"b/palm.stl", "palm"}};
    std::vector<noted> records;
    meios::log_sink_f log{asset_places_fixture::recorder{records}};
    const std::filesystem::path archive = held.write("robot.zip", flipped(archived(entries), "a/package.xml"));
    meios::zip_source zip{meios::zip_input::file(archive), meios::zip_layout::by_manifest(), accepting_damage(), log};
    CHECK(zip.opened());
    CHECK(zip.packages() == std::vector<std::string>{"hand"});
    CHECK(warned(records) == std::vector<std::string>{"a/package.xml"});
    CHECK(include_tree::read_file(zip.path_of("hand", "palm.stl").value()) == "palm");
    CHECK(records.size() == 1);
}
