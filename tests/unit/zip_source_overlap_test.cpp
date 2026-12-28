#include "error_sink.h"
#include "xacro_include_tree.h"
#include "zip_source_fixture.h"
#include "zip_source_limits_fixture.h"

#include <meios/source_zip/zip_layout.h>
#include <meios/source_zip/zip_source.h>
#include <meios/source_zip/zip_options.h>

#include <meios/diagnostic/diagnostic_code.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>

using meios::zip_layout;
using zip_source_fixture::archived;
using zip_source_fixture::record_of;
using zip_source_limits_fixture::opens;

namespace
{

// The stored size stands at byte 20 of the record and the place of the entry's data at byte 42.
constexpr std::size_t stored_size = 20, data_place = 42;

std::string with_field(std::string archive, const std::string &name, std::size_t field, std::size_t value)
{
    const std::size_t from = record_of(archive, name) + field;
    for(std::size_t at = 0; at < 4; ++at)
        archive[from + at] = static_cast<char>(value >> (8 * at) & 0xff);
    return archive;
}

// Every record but the first names the data of the first as its own, which a sound archive never does.
std::string sharing(std::size_t records, std::size_t bytes)
{
    std::vector<zip_source_fixture::entry> entries{{"arm/package.xml", std::string(bytes, 's')}};
    for(std::size_t number = 1; number < records; ++number)
        entries.push_back({"arm/" + std::to_string(number) + "/package.xml", ""});
    std::string archive = archived(entries);
    for(std::size_t number = 1; number < records; ++number)
        archive = with_field(with_field(archive, entries[number].name, stored_size, bytes), entries[number].name, data_place, 0);
    return archive;
}

void refuses(const std::string &archive, const std::string &entry, const meios::zip_options &options, const zip_layout &layout)
{
    const include_tree::tree held;
    error_sink_test::error_sink heard;
    const meios::zip_source zip = zip_source_limits_fixture::opened(held, archive, options, layout, heard);
    CHECK_FALSE(zip.opened());
    REQUIRE(heard.errors.size() == 1);
    INFO(heard.errors.front().message);
    CHECK(heard.errors.front().code == meios::diagnostic_code::archive_entry_refused);
    CHECK(heard.errors.front().message.find("robot.zip!/" + entry + '\'') != std::string::npos);
    CHECK(heard.errors.front().message.find("overlap") != std::string::npos);
}

}

TEST_CASE("entries may store as many bytes together as the archive holds and no more", "[io][zip][source]")
{
    // The second entry's data begins at the archive's start, so that alone it could be nearly as long as the archive.
    const std::string archive = with_field(archived({{"arm/0.stl", std::string(100, 's')}, {"arm/1.stl", "solid"}}), "arm/1.stl", data_place, 0);
    const std::size_t left    = archive.size() - 100;
    CHECK(opens(with_field(archive, "arm/1.stl", stored_size, left), meios::zip_options()));
    refuses(with_field(archive, "arm/1.stl", stored_size, left + 1), "arm/1.stl", meios::zip_options(), zip_layout::by_folder());
}

TEST_CASE("entries that share their data refuse the archive at open, in every layout and under both settings for damage", "[io][zip][source]")
{
    const std::string archive = sharing(500, 100'000);
    for(const meios::zip_options &options : {meios::zip_options(), zip_source_fixture::accepting_damage()})
        for(const zip_layout &layout : {zip_layout::by_folder(), zip_layout::by_manifest(), zip_layout::one_package("bot")})
            refuses(archive, "arm/1/package.xml", options, layout);
}
