#include "xacro_include_tree.h"
#include "flatten_rebased_fixture.h"
#include "load_asset_places_fixture.h"
#include "load_served_document_fixture.h"

#include <meios/urdf.h>

#include <meios/diagnostic/level.h>
#include <meios/diagnostic/log_sink.h>
#include <meios/diagnostic/missing_asset.h>
#include <meios/diagnostic/diagnostic_code.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <fstream>
#include <sstream>
#include <filesystem>
#include <string_view>
#include <system_error>

using asset_places_fixture::attempt;
using asset_places_fixture::load_noted;
using served_document_fixture::writing;
using flatten_rebased_fixture::texts;
using flatten_rebased_fixture::reloads_as;
using flatten_rebased_fixture::round_trip;
using flatten_rebased_fixture::flatten_and_load;

namespace
{

// Greek, Hebrew, Thai and Japanese: letters no single-script code page holds together.
const std::filesystem::path unspelled(u8"\u03B1\u05D0\u0E01\u65E5");
const std::string in_utf8 = "\xCE\xB1\xD7\x90\xE0\xB8\x81\xE6\x97\xA5";

bool code_page_spells(const std::filesystem::path &path)
try
{
    return !path.string().empty();
}
catch(const std::system_error &)
{
    return false;
}

void put(const std::filesystem::path &file, std::string_view text)
{
    std::filesystem::create_directories(file.parent_path());
    std::ofstream(file, std::ios::binary) << text;
}

// A package root whose name no code page can spell, holding a package whose part.xacro names the mesh beside it.
meios::urdf_load_options over_unspelled_root(const include_tree::tree &held, meios::missing_asset on_missing)
{
    const std::filesystem::path root = held.root() / unspelled;
    put(root / "q/part.xacro", writing("a.stl"));
    put(root / "q/a.stl", "mesh");
    std::filesystem::create_directories(root / "q/sub");
    meios::urdf_load_options opts;
    opts.package_roots = {root};
    opts.on_missing    = on_missing;
    return opts;
}

std::filesystem::path top_including(const include_tree::tree &held, std::string_view included)
{
    return held.write("T/top.xacro", include_tree::robot(include_tree::include(included)));
}

bool tells_of_the_code_page(const asset_places_fixture::noted &record, meios::level level)
{
    return record.level == level && record.code == meios::diagnostic_code::unresolved_asset && record.message.find("code page") != std::string::npos
            && record.message.find(in_utf8) != std::string::npos;
}

// One document per way to a mesh in that directory: from an included file, by package, and from a document lying there.
std::vector<std::filesystem::path> documents_naming_the_mesh(const include_tree::tree &held)
{
    const std::filesystem::path there = held.root() / unspelled / "q/top.urdf";
    put(there, writing("a.stl"));
    return {top_including(held, "package://q/part.xacro"), held.write("T/named.urdf", writing("package://q/a.stl")), there};
}

}

TEST_CASE("a mesh under a directory no code page can spell is flattened to its package reference", "[urdf][flatten][mesh][encoding]")
{
    const include_tree::tree held;
    const meios::urdf_load_options opts = over_unspelled_root(held, meios::missing_asset::warn);
    const round_trip trip          = flatten_and_load(top_including(held, "package://q/part.xacro"), opts);

    CHECK(texts(trip.first) == std::vector<std::string>{"package://q/a.stl"});
    if(code_page_spells(unspelled))
    {
        CHECK(trip.first.records.empty());
        reloads_as(trip, {"package://q/a.stl"});
        return;
    }
    REQUIRE(trip.first.records.size() == 1);
    CHECK(tells_of_the_code_page(trip.first.records.front(), meios::level::warn));
}

// The `..` leaves the include without a package to name, so only the directory's own spelling leads to the mesh.
TEST_CASE("a mesh only a directory no code page can spell leads to is flattened to a text that reaches it, or with a warning", "[urdf][flatten][mesh][encoding]")
{
    const include_tree::tree held;
    const meios::urdf_load_options opts = over_unspelled_root(held, meios::missing_asset::warn);
    const round_trip trip          = flatten_and_load(top_including(held, "package://q/sub/../part.xacro"), opts);

    if(code_page_spells(unspelled))
    {
        CHECK(trip.first.records.empty());
        reloads_as(trip, {(std::filesystem::path("..") / unspelled / "q/a.stl").generic_string()});
        return;
    }
    REQUIRE(trip.first.records.size() == 2);
    CHECK(tells_of_the_code_page(trip.first.records.front(), meios::level::warn));
    CHECK(trip.first.records.back().code == meios::diagnostic_code::ambiguous_asset_base);
    CHECK(texts(trip.first) == std::vector<std::string>{"a.stl"});
}

TEST_CASE("a mesh whose path no code page can spell refuses the load instead of throwing", "[urdf][load][mesh][encoding]")
{
    const include_tree::tree held;
    const meios::urdf_load_options opts = over_unspelled_root(held, meios::missing_asset::fail);
    for(const std::filesystem::path &document : documents_naming_the_mesh(held))
    {
        const attempt made = load_noted(document, opts);
        INFO(made.records.size());
        CHECK(made.loaded.has_value() == code_page_spells(unspelled));
        CHECK((made.loaded || tells_of_the_code_page(made.records.front(), meios::level::error)));
    }
}

TEST_CASE("a text sink prints a record located in a directory no code page can spell", "[urdf][load][mesh][encoding]")
{
    const include_tree::tree held;
    const meios::urdf_load_options opts = over_unspelled_root(held, meios::missing_asset::warn);
    const std::filesystem::path there = held.root() / unspelled / "q/lost.urdf";
    put(there, writing("lost.stl"));

    std::ostringstream printed;
    meios::log_sink_s log(printed);
    CHECK(meios::load_urdf(there, opts, log).has_value());
    CHECK(printed.str().find("lost.urdf:") != std::string::npos);
    CHECK(printed.str().find("could not resolve asset 'lost.stl'") != std::string::npos);
}
