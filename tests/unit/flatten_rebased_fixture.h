#ifndef HPP_GUARD_MEIOS_UNIT_FLATTEN_REBASED_FIXTURE_H
#define HPP_GUARD_MEIOS_UNIT_FLATTEN_REBASED_FIXTURE_H

#include "xacro_include_tree.h"
#include "load_asset_origin_fixture.h"
#include "load_asset_places_fixture.h"

#include <meios/urdf.h>
#include <meios/bundle.h>

#include <meios/diagnostic/log_sink.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <fstream>
#include <sstream>
#include <utility>
#include <variant>
#include <optional>
#include <filesystem>
#include <string_view>

namespace flatten_rebased_fixture
{

using asset_places_fixture::attempt;

struct reference
{
    std::string text;
    std::string file;

    bool operator==(const reference &) const = default;
};

inline reference reference_of(const std::string &text, const std::optional<std::string> &resolved)
{
    return {text, resolved.value_or("unresolved")};
}

// Every mesh of a visual, then every material's texture, in the model's order.
inline std::vector<reference> references(const attempt &made)
{
    std::vector<reference> out;
    if(!made.loaded)
        return {{"refused", made.loaded.error().message}};
    for(const meios::link<> &one : made.loaded->robot.links)
        for(const meios::visual<> &shown : one.visuals)
            if(const auto *found = std::get_if<meios::mesh<>>(&shown.geom.shape))
                out.push_back(reference_of(found->filename, found->resolved_path));
    for(const meios::material<> &one : made.loaded->robot.materials)
        if(one.texture)
            out.push_back(reference_of(*one.texture, one.resolved_texture));
    return out;
}

inline std::vector<std::string> texts(const attempt &made)
{
    std::vector<std::string> out;
    for(const reference &one : references(made))
        out.push_back(one.text);
    return out;
}

inline std::vector<std::string> contents(const attempt &made)
{
    std::vector<std::string> out;
    for(const reference &one : references(made))
        out.push_back(include_tree::read_file(one.file));
    return out;
}

inline std::string flattened(const attempt &made)
{
    if(!made.loaded)
        FAIL(made.loaded.error().message);
    meios::log_sink silent;
    std::ostringstream out;
    REQUIRE(meios::flatten(made.loaded->robot, out, silent).status == meios::emit_status::ok);
    return out.str();
}

inline bool names_a_temporary_directory(const std::string &text)
{
    const std::filesystem::path temporary = std::filesystem::temp_directory_path();
    for(const std::filesystem::path &spelled : {temporary, std::filesystem::canonical(temporary)})
        if(asset_places_fixture::slashed(text).find(spelled.generic_string()) != std::string::npos)
            return true;
    return false;
}

struct round_trip
{
    attempt first;
    std::string text;
    attempt again;
};

// The flattened text is loaded, as the original was, from the directory of the document it came from.
template<typename Load>
round_trip flatten_and_load_with(const std::filesystem::path &top, Load load)
{
    attempt first          = load(top);
    const std::string text = flattened(first);

    const std::filesystem::path flat = top.parent_path() / "flat.urdf";
    std::ofstream(flat, std::ios::binary) << text;
    return {std::move(first), text, load(flat)};
}

inline round_trip flatten_and_load(const std::filesystem::path &top, const meios::urdf_load_options &opts = {})
{
    return flatten_and_load_with(top, [&](const std::filesystem::path &document) { return asset_places_fixture::load_noted(document, opts); });
}

inline void reloads_as(const round_trip &trip, const std::vector<std::string> &expected)
{
    CHECK(texts(trip.first) == expected);
    CHECK(references(trip.again) == references(trip.first));
    CHECK(trip.again.records.empty());
    CHECK_FALSE(names_a_temporary_directory(trip.text));
}

}

#endif
