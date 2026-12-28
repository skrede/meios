#ifndef HPP_GUARD_MEIOS_UNIT_ZIP_SOURCE_LIMITS_FIXTURE_H
#define HPP_GUARD_MEIOS_UNIT_ZIP_SOURCE_LIMITS_FIXTURE_H

#include "error_sink.h"
#include "xacro_include_tree.h"

#include <meios/source_zip/zip_input.h>
#include <meios/source_zip/zip_layout.h>
#include <meios/source_zip/zip_source.h>
#include <meios/source_zip/zip_options.h>

#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/diagnostic_code.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <cstdint>
#include <string_view>

namespace zip_source_limits_fixture
{

inline meios::zip_options ceilings(std::uint64_t file_bytes, std::uint64_t total_bytes, std::uint64_t count)
{
    meios::zip_options options;
    options.file_bytes  = file_bytes;
    options.total_bytes = total_bytes;
    options.entries     = count;
    return options;
}

inline meios::zip_source opened(const include_tree::tree &held, const std::string &archive, const meios::zip_options &options, const meios::zip_layout &layout, meios::log_sink &log)
{
    return meios::zip_source{meios::zip_input::file(held.write("robot.zip", archive)), layout, options, log};
}

inline bool opens(const std::string &archive, const meios::zip_options &options, const meios::zip_layout &layout = meios::zip_layout::by_folder())
{
    const include_tree::tree held;
    error_sink_test::error_sink heard;
    const meios::zip_source zip = opened(held, archive, options, layout, heard);
    CHECK(zip.opened() == heard.errors.empty());
    return zip.opened();
}

// An empty entry stands for a refusal that names the archive alone.
inline void refuses(const std::string &archive, const meios::zip_options &options, const std::string &entry, std::string_view ceiling,
                    const meios::zip_layout &layout = meios::zip_layout::by_folder())
{
    const include_tree::tree held;
    error_sink_test::error_sink heard;
    const meios::zip_source zip = opened(held, archive, options, layout, heard);
    CHECK_FALSE(zip.opened());
    REQUIRE(heard.errors.size() == 1);

    const error_sink_test::error_record &record = heard.errors.front();
    const std::string shown                     = entry.empty() ? "robot.zip" : "robot.zip!/" + entry;
    INFO(record.message);
    CHECK(record.code == meios::diagnostic_code::archive_limit_exceeded);
    CHECK(record.message.find(shown + '\'') != std::string::npos);
    CHECK((record.message.find("!/") == std::string::npos) == entry.empty());
    CHECK(record.message.find("ceiling of " + std::string(ceiling)) != std::string::npos);
    CHECK(record.loc.file.generic_string().ends_with(shown));
}

}

#endif
