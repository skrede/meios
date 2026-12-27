#ifndef HPP_GUARD_MEIOS_UNIT_ZIP_SOURCE_SWEEP_H
#define HPP_GUARD_MEIOS_UNIT_ZIP_SOURCE_SWEEP_H

#include "record_locations.h"
#include "load_asset_places_fixture.h"

#include <meios/urdf.h>

#include <meios/diagnostic/load_error.h>
#include <meios/diagnostic/expansion_error.h>
#include <meios/diagnostic/source_location.h>
#include <meios/diagnostic/captured_diagnostic.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <utility>
#include <filesystem>
#include <string_view>

// Finds a scratch path in anything a caller can read. Every scratch directory is named meios- and 32 hexadecimal
// digits, and no test directory is, so the marker needs no separator.
namespace zip_source_sweep
{

inline bool scratch_named(std::string_view text)
{
    constexpr std::string_view marker = "meios-";
    constexpr std::string_view digits = "0123456789abcdef";
    for(std::size_t at = text.find(marker); at != std::string_view::npos; at = text.find(marker, at + 1))
        if(const std::string_view name = text.substr(at + marker.size(), 32); name.size() == 32 && name.find_first_not_of(digits) == std::string_view::npos)
            return true;
    return false;
}

inline void clean(std::string_view what, const std::string &text)
{
    INFO(what << ": " << text);
    CHECK_FALSE(scratch_named(text));
}

inline void clean(std::string_view what, const meios::source_location &at)
{
    clean(what, meios::to_string(at));
}

// Of either record type, the test log's or the library's.
template<typename Record>
void clean(std::string_view what, const std::vector<Record> &records)
{
    for(const Record &each : records)
    {
        clean(what, each.message);
        clean(what, each.loc);
    }
}

inline void clean(std::string_view what, const meios::load_error &error)
{
    clean(what, error.message);
    clean(what, error.loc);
    clean(what, error.diagnostics);
}

inline void clean(std::string_view what, const meios::expansion_error &error)
{
    clean(what, error.message);
    clean(what, error.loc);
}

inline void clean(std::string_view what, const meios::model<> &robot)
{
    for(const record_locations::named_location &each : record_locations::located(robot))
        clean(std::string(what) + ", " + each.member, each.at);
}

inline void clean(const asset_places_fixture::attempt &made)
{
    clean("heard", made.records);
    if(!made.loaded)
        return clean("returned error", made.loaded.error());
    clean("returned record", made.loaded->diagnostics);
    clean("model", made.loaded->robot);
}

inline std::string located(const meios::source_location &at)
{
    return asset_places_fixture::slashed(at.file.string()) + ':' + std::to_string(at.line);
}

// The text with each spelling of the directory gone, so that two loads can be compared.
inline std::string without(std::string text, const std::vector<std::string> &prefixes)
{
    text = asset_places_fixture::slashed(std::move(text));
    for(const std::string &prefix : prefixes)
        for(std::size_t at = text.find(prefix); at != std::string::npos; at = text.find(prefix, at))
            text.erase(at, prefix.size());
    return text;
}

// The real spelling first: on macOS it holds the other as its tail.
inline std::vector<std::string> spellings(const std::filesystem::path &directory)
{
    return {asset_places_fixture::slashed(std::filesystem::canonical(directory).string()) + '/', asset_places_fixture::slashed(directory.string()) + '/'};
}

template<typename Record>
std::vector<std::string> told(const std::vector<Record> &records, const std::vector<std::string> &prefixes)
{
    std::vector<std::string> lines;
    for(const Record &each : records)
        lines.push_back(std::string(meios::to_string(each.code)) + " | " + without(meios::to_string(each.loc), prefixes) + " | " + without(each.message, prefixes));
    return lines;
}

}

#endif
