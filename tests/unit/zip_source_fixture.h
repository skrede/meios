#ifndef HPP_GUARD_MEIOS_UNIT_ZIP_SOURCE_FIXTURE_H
#define HPP_GUARD_MEIOS_UNIT_ZIP_SOURCE_FIXTURE_H

#include "xacro_include_tree.h"
#include "load_asset_places_fixture.h"

#include <meios/source_zip/zip_input.h>
#include <meios/source_zip/zip_layout.h>
#include <meios/source_zip/zip_source.h>

#include <meios/diagnostic/log_sink.h>

#include <catch2/catch_test_macros.hpp>

#include <miniz.h>

#include <string>
#include <vector>
#include <cstddef>
#include <filesystem>

namespace zip_source_fixture
{

struct entry
{
    std::string name;
    std::string bytes;
};

inline std::string archived(const std::vector<entry> &entries, mz_uint level = MZ_NO_COMPRESSION)
{
    mz_zip_archive zip;
    mz_zip_zero_struct(&zip);
    REQUIRE(mz_zip_writer_init_heap(&zip, 0, 0));
    for(const entry &one : entries)
        REQUIRE(mz_zip_writer_add_mem(&zip, one.name.c_str(), one.bytes.data(), one.bytes.size(), level));
    void *held       = nullptr;
    std::size_t size = 0;
    REQUIRE(mz_zip_writer_finalize_heap_archive(&zip, &held, &size));
    const std::string bytes(static_cast<const char *>(held), size);
    mz_free(held);
    mz_zip_writer_end(&zip);
    return bytes;
}

inline meios::zip_source opened_at(const std::filesystem::path &archive, meios::log_sink &log)
{
    return meios::zip_source{meios::zip_input::file(archive), meios::zip_layout::by_folder(), log};
}

inline meios::zip_source opened(const include_tree::tree &held, const std::vector<entry> &entries, meios::log_sink &log)
{
    return opened_at(held.write("robot.zip", archived(entries)), log);
}

inline std::vector<entry> arm()
{
    return {{"arm/urdf/arm.urdf", asset_places_fixture::part_writing("package://arm/meshes/link.stl")},
            {"arm/meshes/link.stl", std::string("solid\0link", 10)},
            {"arm/materials/textures/wood.png", "wood"}};
}

}

#endif
