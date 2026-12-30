#ifndef HPP_GUARD_MEIOS_UNIT_LOAD_ASSET_PLACES_FIXTURE_H
#define HPP_GUARD_MEIOS_UNIT_LOAD_ASSET_PLACES_FIXTURE_H

#include "xacro_include_tree.h"
#include "load_asset_origin_fixture.h"

#include <meios/urdf.h>

#include <meios/diagnostic/level.h>
#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/diagnostic_code.h>
#include <meios/diagnostic/source_location.h>
#include <meios/diagnostic/operation_failure.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <utility>
#include <optional>
#include <algorithm>
#include <filesystem>
#include <string_view>

namespace asset_places_fixture
{

struct noted
{
    meios::level level;
    meios::diagnostic_code code;
    std::string message;
    meios::source_location loc;
    std::optional<meios::operation_failure> cause;
};

struct recorder
{
    void operator()(meios::level level, const std::string &message)
    {
        records.push_back({level, meios::diagnostic_code::unspecified, message, {}, std::nullopt});
    }

    void operator()(meios::level level, const meios::source_location &loc, const std::string &message)
    {
        records.push_back({level, meios::diagnostic_code::unspecified, message, loc, std::nullopt});
    }

    void operator()(meios::level level, meios::diagnostic_code code, const meios::source_location &loc, const std::string &message)
    {
        records.push_back({level, code, message, loc, std::nullopt});
    }

    void operator()(meios::level level, meios::diagnostic_code code, const meios::source_location &loc, const meios::operation_failure &cause, const std::string &message)
    {
        records.push_back({level, code, message, loc, cause});
    }

    std::vector<noted> &records;
};

struct attempt
{
    asset_origin_fixture::load_outcome loaded;
    std::vector<noted> records;
};

inline attempt load_noted(const std::filesystem::path &document, const meios::urdf_load_options &opts = {})
{
    std::vector<noted> records;
    meios::log_sink_f log{recorder{records}};
    asset_origin_fixture::load_outcome loaded = meios::load_urdf(document, opts, log);
    return {std::move(loaded), std::move(records)};
}

inline std::string part_writing(std::string_view filename)
{
    return include_tree::robot(asset_origin_fixture::link_of("a", asset_origin_fixture::mesh(filename)));
}

// A top-level document in the tree's root that includes parts/part.xacro, which writes the one mesh.
inline std::filesystem::path top_over_part(const include_tree::tree &held, std::string_view filename)
{
    held.write("parts/part.xacro", part_writing(filename));
    return held.write("top.xacro", include_tree::robot(include_tree::include("parts/part.xacro")));
}

inline std::string slashed(std::string text)
{
    std::ranges::replace(text, '\\', '/');
    return text;
}

inline bool names(const noted &record, const std::filesystem::path &path)
{
    return slashed(record.message).find(slashed(path.string())) != std::string::npos;
}

inline bool only(const attempt &made, meios::level level, meios::diagnostic_code code)
{
    for(const noted &record : made.records)
        UNSCOPED_INFO(meios::to_string(record.code) << ": " << record.message);
    return made.records.size() == 1 && made.records.front().level == level && made.records.front().code == code;
}

inline bool warns_of_place(const attempt &made)
{
    return only(made, meios::level::warn, meios::diagnostic_code::ambiguous_asset_base);
}

}

#endif
