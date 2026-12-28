#ifndef HPP_GUARD_MEIOS_UNIT_ZIP_SOURCE_FIXTURE_H
#define HPP_GUARD_MEIOS_UNIT_ZIP_SOURCE_FIXTURE_H

#include "xacro_include_tree.h"
#include "load_asset_places_fixture.h"
#include "load_served_document_fixture.h"

#include <meios/source_zip/zip_errc.h>
#include <meios/source_zip/zip_input.h>
#include <meios/source_zip/zip_layout.h>
#include <meios/source_zip/zip_source.h>
#include <meios/source_zip/zip_options.h>

#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/operation_failure.h>

#include <catch2/catch_test_macros.hpp>

#include <miniz.h>

#include <set>
#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <algorithm>
#include <filesystem>
#include <string_view>

namespace zip_source_fixture
{

struct entry
{
    std::string name;
    std::string bytes;
};

inline std::filesystem::path committed(std::string_view kind, std::string_view name)
{
    return std::filesystem::path(MEIOS_ZIP_FIXTURE_DIR) / kind / (std::string(name) + ".zip");
}

// Holds a table to its directory: an archive no row judges fails, as a row without an archive does.
template<typename Rows>
void covers_every_archive(const Rows &rows, std::string_view kind)
{
    std::set<std::string> held;
    for(const std::filesystem::directory_entry &each : std::filesystem::directory_iterator(std::filesystem::path(MEIOS_ZIP_FIXTURE_DIR) / kind))
        held.insert(each.path().stem().string());
    std::set<std::string> judged;
    for(const auto &row : rows)
        judged.insert(std::string(row.file));
    CHECK(judged == held);
}

inline std::string finished(mz_zip_archive &zip)
{
    void *held       = nullptr;
    std::size_t size = 0;
    REQUIRE(mz_zip_writer_finalize_heap_archive(&zip, &held, &size));
    const std::string bytes(static_cast<const char *>(held), size);
    mz_free(held);
    mz_zip_writer_end(&zip);
    return bytes;
}

inline std::string archived(const std::vector<entry> &entries, mz_uint level = MZ_NO_COMPRESSION)
{
    mz_zip_archive zip;
    mz_zip_zero_struct(&zip);
    REQUIRE(mz_zip_writer_init_heap(&zip, 0, 0));
    for(const entry &one : entries)
        REQUIRE(mz_zip_writer_add_mem(&zip, one.name.c_str(), one.bytes.data(), one.bytes.size(), level));
    return finished(zip);
}

// Where the entry's stored bytes begin: APPNOTE 4.3.7 puts the name and an extra field after a fixed 30 bytes.
inline std::size_t data_of(const std::string &archive, const std::string &name)
{
    std::size_t header = archive.find("PK\3\4");
    while(header != std::string::npos && archive.compare(header + 30, name.size(), name) != 0)
        header = archive.find("PK\3\4", header + 1);
    REQUIRE(header != std::string::npos);
    const auto byte = [&archive, header](std::size_t at) { return static_cast<std::size_t>(static_cast<unsigned char>(archive[header + at])); };
    return header + 30 + byte(26) + 256 * byte(27) + byte(28) + 256 * byte(29);
}

inline std::string flipped(std::string archive, const std::string &name)
{
    const std::size_t at = data_of(archive, name);
    archive[at]          = static_cast<char>(~archive[at]);
    return archive;
}

// Where the entry's record in the central directory begins: APPNOTE 4.3.12 puts the name at its byte 46.
inline std::size_t record_of(const std::string &archive, const std::string &name)
{
    std::size_t record = archive.find("PK\1\2");
    while(record != std::string::npos && archive.compare(record + 46, name.size(), name) != 0)
        record = archive.find("PK\1\2", record + 1);
    REQUIRE(record != std::string::npos);
    return record;
}

// The declared size stands at byte 24 of the record.
inline std::string declaring(std::string archive, const std::string &name, std::uint32_t bytes)
{
    const std::size_t field = record_of(archive, name) + 24;
    for(std::size_t at = 0; at < 4; ++at)
        archive[field + at] = static_cast<char>(bytes >> (8 * at) & 0xff);
    return archive;
}

// The central directory then declares one byte more than the entry's data holds.
inline std::string cut_short(std::string archive, const std::string &name)
{
    ++archive[record_of(archive, name) + 24];
    return archive;
}

inline std::string deflated(const std::vector<entry> &entries)
{
    return archived(entries, MZ_BEST_COMPRESSION);
}

inline meios::zip_options accepting_damage()
{
    meios::zip_options options;
    options.damage = meios::zip_damage::refuses_entry;
    return options;
}

inline meios::zip_source opened_at(const std::filesystem::path &archive, meios::log_sink &log, const meios::zip_options &options = {})
{
    return meios::zip_source{meios::zip_input::file(archive), meios::zip_layout::by_folder(), options, log};
}

inline meios::zip_source opened(const include_tree::tree &held, const std::vector<entry> &entries, meios::log_sink &log)
{
    return opened_at(held.write("robot.zip", archived(entries)), log);
}

inline meios::zip_source opened(const include_tree::tree &held, const std::string &archive, const meios::zip_options &options, meios::log_sink &log)
{
    return meios::zip_source{meios::zip_input::file(held.write("robot.zip", archive)), meios::zip_layout::by_folder(), options, log};
}

inline meios::zip_source opened(const include_tree::tree &held, const std::string &archive, const meios::zip_layout &layout, meios::log_sink &log)
{
    return meios::zip_source{meios::zip_input::file(held.write("robot.zip", archive)), layout, log};
}

// Where the source serves its packages from.
inline std::filesystem::path tree_of(const meios::zip_source &zip)
{
    return meios::detail::layer_traits<meios::zip_source>::statement(zip).directories.at(0);
}

inline std::vector<entry> arm()
{
    return {{"arm/urdf/arm.urdf", asset_places_fixture::part_writing("package://arm/meshes/link.stl")},
            {"arm/meshes/link.stl", std::string("solid\0link", 10)},
            {"arm/materials/textures/wood.png", "wood"}};
}

// Of the package arm, for a lower layer that must not stand in for a refused one.
inline std::filesystem::path complete_copy(const include_tree::tree &held)
{
    return served_document_fixture::written(held, "low",
                                            {{"arm", "urdf/arm.urdf", asset_places_fixture::part_writing("package://arm/meshes/link.stl")}, {"arm", "meshes/link.stl", "low"}});
}

// The error of a load that could not read an auxiliary document carries no cause, so there a record gives it.
inline bool blames(const asset_places_fixture::attempt &made, meios::zip_errc error)
{
    const auto caused = [error](const std::optional<meios::operation_failure> &cause) { return cause && cause->operation == meios::operation_kind::unpack && cause->native == error; };
    return !made.loaded && (caused(made.loaded.error().cause) || std::ranges::any_of(made.records, caused, &asset_places_fixture::noted::cause));
}

}

#endif
